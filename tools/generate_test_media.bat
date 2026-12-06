@echo off
setlocal
mkdir "%~dp0..\tests\fixtures\benchmark" 2>nul

echo Generating 60-second 1280x720@30fps test video with burned-in timecode...
ffmpeg -y -f lavfi -i "testsrc2=size=1280x720:rate=30:duration=60" ^
  -vf "drawtext=fontfile='C\:/Windows/Fonts/consola.ttf':text='FRAME %%{n} | PTS %%{pts\:hms}':x=24:y=24:fontsize=36:fontcolor=white:box=1:boxcolor=black@0.65" ^
  -c:v libx264 -pix_fmt yuv420p -preset fast -crf 18 ^
  "%~dp0..\tests\fixtures\benchmark\test_720p30_60s.mp4"

echo Generating 60-second 48kHz stereo test audio (harmonic sweep + pulse)...
ffmpeg -y -f lavfi -i "aevalsrc=0.35*sin(2*PI*440*t)+0.25*sin(2*PI*(660+120*sin(2*PI*0.5*t))*t)|0.35*sin(2*PI*554*t)+0.25*sin(2*PI*(880+120*cos(2*PI*0.5*t))*t):s=48000:d=60" ^
  -c:a pcm_s16le "%~dp0..\tests\fixtures\benchmark\test_48k_stereo_60s.wav"

echo Done! Files created under tests\fixtures\benchmark\
