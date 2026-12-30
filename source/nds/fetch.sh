# Fetch a pinned repository or unpack an optional local source archive.
fetch()
(
    set -e
    dest=$1
    url=$2
    version=$3
    if [ -f "$dest/.psc-version" ] && [ "$(cat "$dest/.psc-version")" = "$version" ]; then
        exit 0
    fi
    if [ -d "$dest/.git" ] && git -C "$dest" rev-parse --verify HEAD >/dev/null 2>&1; then
        test "$(git -C "$dest" rev-parse HEAD)" = "$(git -C "$dest" rev-parse "$version^{commit}")" || {
            echo "Wrong version in $dest. Use a new work directory." >&2
            exit 1
        }
        exit 0
    fi
    mkdir -p "$(dirname "$dest")"
    tmp=$(mktemp -d "$dest.tmp.XXXXXX")
    trap 'rm -rf "$tmp"' EXIT
    if [ -n "${PSC_NDS_ARCHIVES:-}" ]; then
        archive="$PSC_NDS_ARCHIVES/${url##*/}-$version.tar.gz"
        tar -xzf "$archive" --strip-components=1 -C "$tmp"
    else
        git init -q "$tmp"
        git -C "$tmp" fetch -q --depth 1 "$url" "$version"
        git -C "$tmp" -c advice.detachedHead=false checkout -q FETCH_HEAD
    fi
    printf '%s\n' "$version" > "$tmp/.psc-version"
    if [ -d "$dest" ]; then rmdir "$dest"; fi
    mv "$tmp" "$dest"
)
