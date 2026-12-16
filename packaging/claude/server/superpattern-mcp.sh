#!/bin/sh
# Starts the installed SuperPattern's AI bridge. $1: the program (the extension's setting).
exec "${1:-/Applications/SuperPattern.app/Contents/MacOS/superpattern-mcp}" --mcp
