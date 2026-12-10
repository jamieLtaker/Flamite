#!/bin/bash
rm -rf ./build/assets
cp -r ./assets ./build/
cd "$(dirname "$0")/build"
cmake --build .
echo "Done. Press Enter to close."