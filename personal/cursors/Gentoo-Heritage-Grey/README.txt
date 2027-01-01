Gentoo Heritage Grey — X11 cursor theme
Converted from the supplied Grey Cursor Set by RIDDLER:
http://www.rw-designer.com/cursor-set/grey
Original author notices and Creative Commons Attribution + Share Alike terms
are preserved in original-readme.txt. The original ANI files also contain
Microsoft Corporation, Copyright 1995 metadata (Hour Glass and Application
Starting Hour Glass); this conversion does not verify ownership or licensing
of those individual assets. For personal use with your existing files.

Installation (as your regular user):
  mkdir -p ~/.local/share/icons
  tar -xzf gentoo-heritage-grey-cursors.tar.gz -C ~/.local/share/icons

Add these lines to your X11 session startup before exec sxwm:
  export XCURSOR_THEME=Gentoo-Heritage-Grey
  export XCURSOR_SIZE=32

Also add to ~/.Xresources:
  Xcursor.theme: Gentoo-Heritage-Grey
  Xcursor.size: 32

Run xrdb -merge ~/.Xresources and restart your X11 session.
Some legacy X11 programs or window managers may use their own cursors.
No changes to SXWM itself are made. Original hotspots and frame timing
are retained (Windows jiffies rounded to milliseconds).
