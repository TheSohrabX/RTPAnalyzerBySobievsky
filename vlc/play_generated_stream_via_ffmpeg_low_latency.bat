@echo off

ffplay.exe ^
-protocol_whitelist file,udp,rtp ^
-fflags nobuffer+discardcorrupt ^
-flags low_delay ^
-avioflags direct ^
-analyzeduration 0 ^
-probesize 32 ^
-max_delay 0 ^
generated_stream.sdp

pause