import glob
import json
import logging
import os
import secrets
import shutil
import time

import tornado.ioloop
import tornado.web
from tornado.escape import json_encode

import webtiles
from webtiles import auth, config, server, userdb, ws_handler


def _env_int(name, default):
    try:
        return int(os.environ.get(name, str(default)))
    except ValueError:
        return default


def _active_guest_count():
    return sum(
        1 for s in list(ws_handler.sockets)
        if (getattr(s, "username", None) or "").startswith("wanderer_")
    )


def _active_ip_count(remote_ip):
    if not remote_ip:
        return 0
    count = 0
    for s in list(ws_handler.sockets):
        req = getattr(s, "request", None)
        if req and getattr(req, "remote_ip", None) == remote_ip and getattr(s, "process", None):
            count += 1
    return count


class LobbyHandler(tornado.web.RequestHandler):
    def get(self):
        games = []
        url_base = config.get('lobby_url')
        for s in list(ws_handler.sockets):
            if not s.username or not s.process or not s.show_in_lobby():
                continue

            game = dict(
                name=s.username,
                game_id=s.game_id,
                idle_time=s.process.idle_time(),
                viewers=s.process.watcher_count(),
                )
            if url_base:
                game['watch_url'] = url_base + "#watch-" + s.username
            for k in ('v', 'vlong', 'tiles', 'race', 'cls', 'char', 'xl',
                        'title', 'place', 'god', 'turn', 'dur'):
                game[k] = s.process.where.get(k, "")

            if s.process.last_milestone:
                game["milestone"] = s.process.last_milestone.get("milestone", "")
            else:
                game["milestone"] = ""

            games.append(game)
        self.write(json_encode(games))


class VersionHandler(tornado.web.RequestHandler):
    def get(self):
        self.write(json_encode(server.version_data()))


class HealthHandler(tornado.web.RequestHandler):
    def get(self):
        self.set_header("Content-Type", "application/json; charset=utf-8")
        self.set_header("Cache-Control", "no-store")
        self.write(json_encode({
            "status": "ok",
            "service": "frogcrawl-webtiles",
            "active_sockets": len(ws_handler.sockets),
        }))


class LiveGamesHandler(tornado.web.RequestHandler):
    def get(self):
        games = []
        url_base = config.get("lobby_url") or "https://frogcrawl.crawlband.org/"
        for s in list(ws_handler.sockets):
            if not s.username or not s.process or not s.show_in_lobby():
                continue
            where = s.process.where
            try:
                xl = int(where.get("xl", 1) or 1)
            except (TypeError, ValueError):
                xl = 1
            games.append({
                "user": s.username,
                "game": s.game_id,
                "char": where.get("char", ""),
                "personality": where.get("personality", ""),
                "xl": xl,
                "place": where.get("place", "D:1"),
                "god": where.get("god", ""),
                "spectators": s.process.watcher_count(),
                "idle_time": int(s.process.idle_time()),
                "watch_url": url_base.rstrip("/") + "/#watch-" + s.username,
            })
        self.set_header("Content-Type", "application/json; charset=utf-8")
        self.set_header("Cache-Control", "public, max-age=10, stale-while-revalidate=30")
        self.write(json_encode({"status": "online", "games": games}))


class GuestSessionHandler(tornado.web.RequestHandler):
    def post(self):
        self.set_header("Content-Type", "application/json; charset=utf-8")
        self.set_header("Cache-Control", "no-store")

        # Resume existing valid login cookie without minting a duplicate guest.
        existing_cookie = self.get_cookie("login")
        if existing_cookie:
            user, ok = auth.check_login_cookie(existing_cookie)
            if ok and user:
                self.write(json_encode({
                    "username": user,
                    "cookie": existing_cookie,
                    "default_game": "frogcrawl-0.1",
                    "resumed": True,
                }))
                return

        max_guests = _env_int("FROGCRAWL_MAX_GUESTS", 16)
        max_per_ip = _env_int("FROGCRAWL_MAX_GAMES_PER_IP", 2)
        if _active_guest_count() >= max_guests:
            self.set_status(429)
            self.write(json_encode({"error": "Guest lobby is currently full. Please register or try again shortly."}))
            return
        if _active_ip_count(self.request.remote_ip) >= max_per_ip:
            self.set_status(429)
            self.write(json_encode({"error": "Per-IP active game limit reached."}))
            return

        username = None
        for _ in range(8):
            candidate = "wanderer_" + secrets.token_hex(3)
            pw = secrets.token_urlsafe(24)
            err = userdb.register_guest_user(candidate, pw)
            if err is None:
                username = candidate
                break

        if not username:
            self.set_status(503)
            self.write(json_encode({"error": "Unable to provision guest account."}))
            return

        cookie = auth.log_in_as_user(self, username)
        self.write(json_encode({
            "username": username,
            "cookie": cookie,
            "default_game": "frogcrawl-0.1",
            "resumed": False,
        }))


def _rename_user_files(old_user, new_user):
    """Best-effort atomic rename of per-user rc, morgue, ttyrec, and save files."""
    for rel_src, rel_dst in [
        (os.path.join("rcs", old_user + ".rc"), os.path.join("rcs", new_user + ".rc")),
        (os.path.join("rcs", old_user + ".macro"), os.path.join("rcs", new_user + ".macro")),
        (os.path.join("rcs", old_user), os.path.join("rcs", new_user)),
        (os.path.join("morgues", old_user), os.path.join("morgues", new_user)),
        (os.path.join("rcs", "ttyrecs", old_user), os.path.join("rcs", "ttyrecs", new_user)),
    ]:
        if os.path.exists(rel_src) and not os.path.exists(rel_dst):
            try:
                os.rename(rel_src, rel_dst)
            except OSError:
                logging.warning("Failed renaming %s -> %s", rel_src, rel_dst, exc_info=True)

    for save_path in glob.glob(os.path.join("saves", "*", old_user + ".*")):
        base_dir, fname = os.path.split(save_path)
        new_fname = new_user + fname[len(old_user):]
        dst = os.path.join(base_dir, new_fname)
        if not os.path.exists(dst):
            try:
                os.rename(save_path, dst)
            except OSError:
                logging.warning("Failed renaming save %s -> %s", save_path, dst, exc_info=True)


class ClaimAccountHandler(tornado.web.RequestHandler):
    def post(self):
        self.set_header("Content-Type", "application/json; charset=utf-8")
        self.set_header("Cache-Control", "no-store")

        existing_cookie = self.get_cookie("login")
        if not existing_cookie:
            self.set_status(401)
            self.write(json_encode({"error": "No active guest session cookie."}))
            return

        old_user, ok = auth.check_login_cookie(existing_cookie)
        if not ok or not old_user or not old_user.startswith("wanderer_"):
            self.set_status(403)
            self.write(json_encode({"error": "Only guest sessions can be claimed."}))
            return

        # Reject while a live crawl subprocess holds save/rc files open.
        for s in list(ws_handler.sockets):
            if getattr(s, "username", None) == old_user and getattr(s, "process", None):
                self.set_status(409)
                self.write(json_encode({
                    "error": "Please save & exit to the lobby before claiming your account.",
                }))
                return

        try:
            body = json.loads(self.request.body.decode("utf-8") or "{}")
        except (UnicodeDecodeError, ValueError):
            body = {}

        new_user = (body.get("username") or "").strip()
        passwd = body.get("password") or ""
        err = userdb.claim_guest_account(old_user, new_user, passwd)
        if err:
            self.set_status(400)
            self.write(json_encode({"error": err}))
            return

        _rename_user_files(old_user, new_user)
        auth.forget_login_cookie(existing_cookie)
        new_cookie = auth.log_in_as_user(self, new_user)
        self.write(json_encode({
            "ok": True,
            "username": new_user,
            "cookie": new_cookie,
        }))


def _guest_last_mtime(username):
    mtimes = []
    candidates = [
        os.path.join("rcs", username + ".rc"),
        os.path.join("rcs", username),
    ] + glob.glob(os.path.join("saves", "*", username + ".*"))
    for path in candidates:
        if os.path.exists(path):
            try:
                mtimes.append(os.path.getmtime(path))
            except OSError:
                pass
    return max(mtimes) if mtimes else 0.0


def reap_idle_guests():
    """Remove unclaimed DGLACCT_GUEST accounts idle past FROGCRAWL_GUEST_TTL_SEC."""
    ttl = _env_int("FROGCRAWL_GUEST_TTL_SEC", 86400)
    now = time.time()
    active_users = {
        getattr(s, "username", "") for s in list(ws_handler.sockets)
    }
    try:
        guests = userdb.list_guest_usernames()
    except Exception:
        logging.warning("Guest reaper failed querying guest users", exc_info=True)
        return

    reaped = 0
    for uname in guests:
        if uname in active_users:
            continue
        last_mtime = _guest_last_mtime(uname)
        if last_mtime > 0 and (now - last_mtime) < ttl:
            continue
        userdb.delete_guest_user(uname)
        for p in [
            os.path.join("rcs", uname + ".rc"),
            os.path.join("rcs", uname + ".macro"),
        ] + glob.glob(os.path.join("saves", "*", uname + ".*")):
            try:
                if os.path.isfile(p):
                    os.remove(p)
            except OSError:
                pass
        for d in [
            os.path.join("rcs", uname),
            os.path.join("morgues", uname),
            os.path.join("rcs", "ttyrecs", uname),
        ]:
            try:
                if os.path.isdir(d):
                    shutil.rmtree(d)
            except OSError:
                pass
        reaped += 1
    if reaped:
        logging.info("FrogCrawl guest reaper removed %d expired guest account(s).", reaped)


def start_guest_reaper():
    """Schedule periodic 60-minute cleanup of expired guest accounts."""
    def _tick():
        reap_idle_guests()
        tornado.ioloop.IOLoop.current().call_later(3600, _tick)

    tornado.ioloop.IOLoop.current().call_later(3600, _tick)
