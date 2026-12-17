mod backend
# mod display
# mod watch

default:
    @just --list --list-submodules

# Install the git hooks (prek) into the shared .git/config, so the hub and all worktrees use them
setup:
    prek install --scope repo --prepare-hooks
