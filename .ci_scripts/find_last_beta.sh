#!/usr/bin/env bash
# Prints VERSION=... and BETA_TAG=... of the newest released beta whose commit is part of HEAD.
# Fails if HEAD has other source code than that beta, because its files would not match the branch.
set -euo pipefail

BETAS=$(gh api "repos/$GH_REPO/releases?per_page=100" \
  --jq '.[] | select(.draft | not) | .tag_name | select(test("^v[0-9.]+-3d-beta$"))' | sort -rV)

for TAG in $BETAS; do
  COMMIT=$(git rev-parse -q --verify "refs/tags/$TAG^{commit}") || continue
  git merge-base --is-ancestor "$COMMIT" HEAD || continue
  if ! git diff --quiet "$COMMIT" HEAD -- . ':!.github' ':!.ci_scripts' ':!saves' ':(exclude,glob)**/*.md'; then
    echo "The source differs from $TAG, the last beta released from this branch's history:" >&2
    git diff --stat "$COMMIT" HEAD -- . ':!.github' ':!.ci_scripts' ':!saves' ':(exclude,glob)**/*.md' >&2
    echo "Release this code as a beta first, then run this workflow again." >&2
    exit 1
  fi
  VERSION=${TAG#v}
  echo "VERSION=${VERSION%-3d-beta}"
  echo "BETA_TAG=$TAG"
  exit 0
done
echo "No released beta found in this branch" >&2
exit 1
