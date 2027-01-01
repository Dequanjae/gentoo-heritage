#!/bin/bash
set -u
base=$HOME/.local/share/heritage
mkdir -p "$HOME/.config/heritage"
shopt -s nullglob nocaseglob
last=
while :; do
 pics=("$base"/Wallpaper/*.{webp,jpg,jpeg,png} "$HOME"/Pictures/Wallpapers/*.{webp,jpg,jpeg,png})
 if ((${#pics[@]})); then
  i=$((RANDOM % ${#pics[@]}))
  if [[ ${pics[i]} == "$last" ]]; then i=$(((i+1)%${#pics[@]})); fi
  last=${pics[i]}
  feh --no-fehbg --bg-fill "$last" || echo "Unable to load $last"
 fi
 seconds=$(cat "$HOME/.config/heritage/wallpaper-interval" 2>/dev/null || echo 600)
 [[ $seconds =~ ^[1-9][0-9]{0,4}$ ]] || seconds=600
 sleep "$seconds" & child=$!
 trap 'kill "$child" 2>/dev/null || :;exit' TERM INT HUP
 wait "$child"
done
