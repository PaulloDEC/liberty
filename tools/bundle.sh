#!/bin/sh
# Build a source bundle (no game data) into work/hh_port_<date>.zip
cd "$(dirname "$0")/../.."
out="work/hh_port_$(date +%Y%m%d_%H%M).zip"
rm -f "$out"
zip -qr "$out" port -x "port/build/*" -x "*.pyc" -x "*/__pycache__/*"
echo "$out"
