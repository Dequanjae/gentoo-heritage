#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
case ${1:-} in
 system) shift; exec bash dependencies.install "$@";;
 user) shift; exec bash desktop.install "$@";;
 check) exec bash tests/check.sh;;
 *) echo "Usage: bash install.sh system [core|apps|all|plan] | user [--xinitrc] | check";exit 2;;
esac
