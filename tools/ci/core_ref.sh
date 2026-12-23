#!/bin/sh
# Prints the ForeverCore commit that the release build and the release use: the one in forever/PINNED_CORE.
# BUILD_CORE_REF (a CI variable: branch, tag or commit) overrides it. Either way the commit is fetched from the core
# repository first, so a pin that cannot be fetched stops here and not half way through a build.
# Run from the module root. CORE_REPO_URL overrides the core repository.
# The small repository it fetches into stays in the temporary folder; CI containers are thrown away after the job.
url=${CORE_REPO_URL:-https://github.com/Karrz1/ForeverCore.git}
ref=${BUILD_CORE_REF:-}
from="BUILD_CORE_REF"
fail() { echo "ERROR: $*" >&2; exit 1; }

if [ -z "$ref" ]; then
    from="forever/PINNED_CORE"
    [ -f forever/PINNED_CORE ] || fail "forever/PINNED_CORE is missing: no core commit to build against"
    ref=$(tr -d ' \t\r\n' < forever/PINNED_CORE)
    case "$ref" in *[!0-9a-f]*) ref="" ;; esac
    [ "${#ref}" -eq 40 ] || fail "forever/PINNED_CORE does not hold a 40-character commit id"
fi
case "$ref" in -*|*[!A-Za-z0-9._/-]*) fail "$from is not a branch, tag or commit name" ;; esac

repo=$(mktemp -d) || fail "no temporary folder"
git init -q "$repo" && git -C "$repo" fetch -q --depth 1 --filter=blob:none "$url" "$ref" >&2 \
    || fail "cannot fetch ForeverCore commit $ref (from $from) from $url"
sha=$(git -C "$repo" rev-parse -q --verify 'FETCH_HEAD^{commit}') || fail "$ref (from $from) is not a commit"
echo "$sha"
