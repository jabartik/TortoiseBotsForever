#!/bin/sh
# One-time, per-clone (or per-worktree) setup for the merge driver named in .gitattributes.
#
# Without this the attribute merge=tbf-regen has no driver and git falls back to its normal 3-way
# merge of the generated files (conflict markers; CHANGELOG.md's merge=union still works, it is
# built in). Run once in each clone/worktree where you merge:
#
#     tools/setup-git-merge.sh

set -eu

git rev-parse --show-toplevel >/dev/null

git config merge.tbf-regen.name "TBF regenerate generated file"
git config merge.tbf-regen.driver "tools/git-merge-regen.sh %O %A %B %P"

echo "tbf-regen: merge driver configured in $(git rev-parse --absolute-git-dir)"
echo "tbf-regen: after a merge that touches generated files run tools/regen-after-merge.sh"
echo "tbf-regen: undo with: git config --unset merge.tbf-regen.driver; git config --unset merge.tbf-regen.name"
