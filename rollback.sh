#!/bin/sh
set -eu
[ "$#" = 1 ] || exit 2
printf 'Restore backed-up files and remove new ones, overwriting later edits? [y/N] '
read -r confirm
case "$confirm" in y|Y) exec python3 "$(dirname "$0")/deploy.py" --restore "$1";; esac
