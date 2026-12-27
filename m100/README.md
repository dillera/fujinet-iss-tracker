# ISS tracker for the Tandy Model 100 / 102

A FujiNet kernel app for the Model 100 / 102 (see
[FujiM100](https://github.com/dillera/FujiM100)): pick `ISSTRK.CO` in the
FujiNet launcher. The LCD shows a 200x64 world map (the C64 port's map,
scaled by `src/mkmap.py`) with the station as a blinking cross and a dotted
trail of earlier fixes, and the latitude, longitude and UTC time of the fix
on the right. A new fix every 15 seconds; `R` fetches one now, `Q` or `ESC`
goes back to the launcher.

Built with z88dk (`+m100`) by FujiM100's `scripts/build-iss.sh`, against its
FujiNet kernel and fujinet-lib compatible network calls.
