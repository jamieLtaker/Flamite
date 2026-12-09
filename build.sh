#!/bin/bash
cd "$(dirname "$0")/build"
cmake --build .
echo "Done. Press Enter to close."
read