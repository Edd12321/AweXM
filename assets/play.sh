#!/bin/sh
die () {
	echo >&2 "$@"
	exit 1
}

[ "$#" -eq 1 ] || die expected module filename.
command -v ffmpeg > /dev/null || die please install ffmpeg.
command -v ffplay > /dev/null || die please install ffplay.

echo "This is the old non-GUI player which just pipes to ffplay"
echo "To use the new fancy GUI launch: awexm_main gui"
read -p "Are you sure you want to continue? [Y/n] " opt
case "$opt" in
	Y|y)
		;;
	N|n)
		exit
		;;
	*)
		exit 1
		;;
esac

read -p "(N)ice mode or (R)aw mode? " opt
case "$opt" in
	N|n)
		;;
	R|r)
		;;
	*)
		exit 1
		;;
esac

P="$(dirname "$(realpath "$(which "$0")")")"
export PATH="$P:$P/..:$P/build:$P/../build:$PATH"
[ -f "$1" ] || die "$1": no such file or directory.

if awexm_main dump "$1" > /dev/null; then
	if [ "$opt" = R ] || [ "$opt" = r ]; then
		awexm_main piperaw "$1" | ffplay -f s16le -ar 48000 -ch_layout stereo -i pipe:0 -autoexit
		exit
	fi
	awexm_main pipenice "$1" | {
		read n
		T="$((n + 2))"
		i=0
		str=""
		while [ "$i" -lt "$n" ]; do
			str="$str|c$i=c$((i + 2))"
			i=$((i + 1))
		done
		ffmpeg 2>/dev/null \
			-f s16le -ar 48000 -ch_layout "${T} channels" -i pipe:0 \
			-filter_complex "
				[0:a]pan=stereo|c0=c0|c1=c1[out1];
				[0:a]pan=${n}C${str},showwaves=mode=p2p:split_channels=1:r=120:s=1920x1080:colors=lime[out0]
			" \
			-map "[out0]" -map "[out1]" \
			-c:v rawvideo -pix_fmt yuv420p \
			-c:a pcm_s16le -f nut - | ffplay >/dev/null 2>/dev/null -autoexit -i pipe:0 -x 960 -y 540
	}
fi
