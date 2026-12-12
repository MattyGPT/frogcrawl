#!/bin/sh
set -eu

STATE_DIR="${FROGCRAWL_STATE_DIR:-/var/lib/frogcrawl}"
PREBUILT_DIR="/opt/frogcrawl/prebuilt-cache"
SLOTS="frogcrawl-0.1 frogcrawl-sprint frogcrawl-dev"

# Ensure writable state directories exist (required on fresh volumes under read_only: true).
mkdir -p \
    "${STATE_DIR}/db" \
    "${STATE_DIR}/rcs/running" \
    "${STATE_DIR}/rcs/ttyrecs" \
    "${STATE_DIR}/morgues"

for slot in ${SLOTS}; do
    slot_dir="${STATE_DIR}/saves/${slot}"
    mkdir -p "${slot_dir}"

    # Clean up any interrupted seed staging dirs from a previous crash.
    rm -rf "${slot_dir}"/.cache.*.seeding.*

    # Atomically seed the versioned cache.<VER> directory from the image if missing.
    if [ -d "${PREBUILT_DIR}" ]; then
        for cache_src in "${PREBUILT_DIR}"/cache.*; do
            [ -d "${cache_src}" ] || continue
            cache_name="$(basename "${cache_src}")"
            cache_dst="${slot_dir}/${cache_name}"
            if [ ! -d "${cache_dst}" ]; then
                tmp_dst="${slot_dir}/.${cache_name}.seeding.$$"
                rm -rf "${tmp_dst}"
                cp -a "${cache_src}" "${tmp_dst}"
                mv "${tmp_dst}" "${cache_dst}"
            fi
        done
    fi

    # Fast cache check (~0.1s when warm); self-heals if dat/ mtimes ever drift,
    # and never touches player saves.
    TERM=dumb ./crawl -dir "./saves/${slot}" -builddb >/dev/null
done

exec python3 webserver/server.py "$@"
