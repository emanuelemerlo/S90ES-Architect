#!/usr/bin/env bash
# Firma degli aggiornamenti (UPD-06): firma Ed25519 di un file (di solito SHA256SUMS.txt) in <file>.sig,
# 64 byte grezzi, con la chiave privata del secret FIRMA_PRIVATE_KEY (PEM). Poi la ricontrolla con la
# chiave pubblica scritta nell'app (nucleo/src/signature.cpp), così una chiave sbagliata ferma la release.
set -euo pipefail
file="$1"
if [ -z "${FIRMA_PRIVATE_KEY:-}" ]; then
  echo "::error::Secret FIRMA_PRIVATE_KEY missing: the release cannot be signed"
  exit 1
fi
dir="$(mktemp -d)"
trap 'rm -rf "$dir"' EXIT
umask 077
printf '%s\n' "$FIRMA_PRIVATE_KEY" > "$dir/key.pem"
openssl pkeyutl -sign -inkey "$dir/key.pem" -rawin -in "$file" -out "$file.sig"
# Chiave pubblica dell'app (firma_pub.pem)
printf -- '-----BEGIN PUBLIC KEY-----\nMCowBQYDK2VwAyEAfTjSukUMyNJWAC0KKqneOvE55PKEv89VFNJ1943l89Q=\n-----END PUBLIC KEY-----\n' > "$dir/pub.pem"
openssl pkeyutl -verify -pubin -inkey "$dir/pub.pem" -rawin -in "$file" -sigfile "$file.sig"
echo "Signed $(basename "$file") ($(stat -c %s "$file.sig") bytes)"
