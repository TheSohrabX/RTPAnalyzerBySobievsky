@echo off
setlocal enabledelayedexpansion
title VLC RTP Player Launcher

echo ======================================================
echo           RTP Live Stream Player for VLC
echo ======================================================
echo.

:: Detect VLC installation path
set "VLC_PATH="
if exist "C:\Program Files\VideoLAN\VLC\vlc.exe" (
    set "VLC_PATH=C:\Program Files\VideoLAN\VLC\vlc.exe"
) else if exist "C:\Program Files (x86)\VideoLAN\VLC\vlc.exe" (
    set "VLC_PATH=C:\Program Files (x86)\VideoLAN\VLC\vlc.exe"
)

if "%VLC_PATH%"=="" (
    echo [ERROR] VLC media player was not found in standard paths!
    echo Please install VLC or enter its full path manually.
    set /p "VLC_PATH=Enter VLC executable path: "
    if not exist "!VLC_PATH!" (
        echo Invalid VLC path. Exiting...
        pause
        exit /b 1
    )
)

echo Found VLC at: "%VLC_PATH%"
echo.

:: Configuration prompts with defaults
set "DEFAULT_IP=127.0.0.1"
set "DEFAULT_VPORT=5004"
set "DEFAULT_APORT=5006"
set "DEFAULT_VCODEC=H264"
set "DEFAULT_ACODEC=opus"
set "DEFAULT_CACHING=200"

set /p "TARGET_IP=Enter listening/source IP [%DEFAULT_IP%]: "
if "%TARGET_IP%"=="" set "TARGET_IP=%DEFAULT_IP%"

set /p "VIDEO_PORT=Enter Video RTP Port [%DEFAULT_VPORT%]: "
if "%VIDEO_PORT%"=="" set "VIDEO_PORT=%DEFAULT_VPORT%"

set /p "AUDIO_PORT=Enter Audio RTP Port [%DEFAULT_APORT%]: "
if "%AUDIO_PORT%"=="" set "AUDIO_PORT=%DEFAULT_APORT%"

set /p "VIDEO_CODEC=Enter Video Codec (H264/VP8) [%DEFAULT_VCODEC%]: "
if "%VIDEO_CODEC%"=="" set "VIDEO_CODEC=%DEFAULT_VCODEC%"

set /p "AUDIO_CODEC=Enter Audio Codec (opus/PCMU) [%DEFAULT_ACODEC%]: "
if "%AUDIO_CODEC%"=="" set "AUDIO_CODEC=%DEFAULT_ACODEC%"

set /p "NETWORK_CACHING=Enter network caching in ms (latency buffer) [%DEFAULT_CACHING%]: "
if "%NETWORK_CACHING%"=="" set "NETWORK_CACHING=%DEFAULT_CACHING%"

:: Determine RTP payload type for video (H264 = 96, VP8 = 97)
set "VIDEO_PT=96"
if /i "%VIDEO_CODEC%"=="VP8" (
    set "VIDEO_PT=97"
)

:: Determine RTP clock rate and payload type for audio
set "AUDIO_RATE=48000/2"
set "AUDIO_PT=98"
if /i "%AUDIO_CODEC%"=="PCMU" (
    set "AUDIO_RATE=8000/1"
    set "AUDIO_PT=0"
)

:: Generate dynamic temporary SDP file in current directory
set "SDP_FILE=%~dp0generated_stream.sdp"

(
    echo v=0
    echo o=- 0 0 IN IP4 %TARGET_IP%
    echo s=RTP Live Stream
    echo c=IN IP4 %TARGET_IP%
    echo t=0 0
    echo m=video %VIDEO_PORT% RTP/AVP !VIDEO_PT!
    echo a=rtpmap:!VIDEO_PT! %VIDEO_CODEC%/90000
    echo m=audio %AUDIO_PORT% RTP/AVP !AUDIO_PT!
    echo a=rtpmap:!AUDIO_PT! %AUDIO_CODEC%/%AUDIO_RATE%
) > "%SDP_FILE%"

echo.
echo ======================================================
echo Generated SDP: "%SDP_FILE%"
echo Video: %VIDEO_CODEC% on port %VIDEO_PORT%
echo Audio: %AUDIO_CODEC% on port %AUDIO_PORT%
echo Target IP: %TARGET_IP%
echo Caching Buffer: %NETWORK_CACHING% ms
echo ======================================================
echo.
echo Launching VLC...
start "" "%VLC_PATH%" "%SDP_FILE%" --network-caching=%NETWORK_CACHING%

exit /b 0
