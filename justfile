mod backend
# mod display
# mod watch

default:
    @just --list --list-submodules

# Install the git hooks (prek); once per clone, worktrees share them
setup:
    prek install --prepare-hooks
