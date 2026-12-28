#!/bin/sh
# 2wist on the Apps shelf of BananaOS (run-store-app leaves both panels on). Goes to /data/store/tiles/2wist.sh, its picture to tiles/media/box/2wist.png.
# It lies outside the program, so it can bring the old version back when an update broke off or the new one does not start (menu/update.py). 2wist-recover 1
H=${TWIST_HOME:-/data/2wist} U=$H/updates
if [ -f "$U/pending" ]; then
	if [ -f "$U/ready" ] && [ ! -f "$U/tried" ]; then : >"$U/tried"	# first start of the new version: its list takes "pending" away
	else
		# Every part lies in previous/ from the moment it was moved out until it is back, so this may be broken off and done again
		rm -rf "$U/failed"; mkdir -p "$U/failed"
		for n in app menu VERSION FILES.txt LICENSE.txt NOTICES.txt INSTALL.txt INSTALL.ko.txt; do
			[ -e "$U/previous/$n" ] || continue
			if [ -e "$H/$n" ]; then rm -rf "$U/failed/$n"; mv "$H/$n" "$U/failed/$n" || exit 1; fi
			mv "$U/previous/$n" "$H/$n" || exit 1
		done
		sync; rm -f "$U/pending"; : >"$U/undone"
	fi
	sync
fi
for f in "$H/app/2wist" "$H/menu/2wist-menu" "$H/menu/2wist-id"; do
	[ -x "$f" ] || chmod 755 "$f" || exit 1	# some unpackers drop the executable bits
done
export TWIST_TILE="$0"
exec sh "$H/menu/2wist.sh"
