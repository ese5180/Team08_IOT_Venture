#!/usr/bin/env bash
set -euo pipefail

app_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_dir="$(dirname "$app_dir")"
mcuboot_dir="$(west list mcuboot -f '{abspath}')"
key_file="$app_dir/keys/smartcalf-private.pem"

mkdir -p "$app_dir/keys"

if [ ! -f "$key_file" ]; then
    python3 "$mcuboot_dir/scripts/imgtool.py" keygen \
        -k "$key_file" -t ecdsa-p256
    chmod 600 "$key_file"
    echo "Generated a signing key. Back it up securely."
fi

west build \
    -p always \
    --sysbuild \
    -b xiao_ble/nrf52840/sense \
    -d "$repo_dir/build" \
    "$app_dir" \
    -- \
    "-DSB_CONFIG_BOOT_SIGNATURE_KEY_FILE=\"$key_file\""
