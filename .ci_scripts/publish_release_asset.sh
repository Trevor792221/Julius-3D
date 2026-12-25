#!/bin/bash
# Uploads a build to the release named by $RELEASE_TAG, then removes the files of earlier builds
# for the same platform (same name ending), so the release always holds only the latest version.
# For betas it also uploads a copy without the version in its name, which the download buttons in the
# README point to, so their links stay the same.
# Usage: publish_release_asset.sh <file> <platform-suffix, e.g. -android.apk>
set -e
FILE="$1"
SUFFIX="$2"
NAME=$(basename "$FILE")
gh release upload "$RELEASE_TAG" "$FILE" --clobber
LASTING=""
if [ "$RELEASE_TAG" = "3d-beta-latest" ]; then
    LASTING="julius-3d-beta$SUFFIX"
    COPIES=$(mktemp -d)
    cp "$FILE" "$COPIES/$LASTING"
    gh release upload "$RELEASE_TAG" "$COPIES/$LASTING" --clobber
fi
RELEASE_ID=$(gh api "repos/$GH_REPO/releases/tags/$RELEASE_TAG" --jq '.id')
gh api "repos/$GH_REPO/releases/$RELEASE_ID/assets?per_page=100" --jq '.[] | "\(.id) \(.name)"' |
while read -r ID ASSET; do
    if [ "$ASSET" != "$NAME" ] && [ "$ASSET" != "$LASTING" ] && [ "${ASSET%"$SUFFIX"}" != "$ASSET" ]; then
        echo "Removing old build $ASSET"
        gh api -X DELETE "repos/$GH_REPO/releases/assets/$ID"
    fi
done
