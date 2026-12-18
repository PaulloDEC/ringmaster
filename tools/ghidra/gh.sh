#!/bin/bash
# usage: gh.sh Script.java args...   (runs against kpc:/d3d.ren unless PROG set)
export JAVA_HOME=${JAVA_HOME:-/usr/lib/jvm/java-25-openjdk-amd64} PATH=${JAVA_HOME:-/usr/lib/jvm/java-25-openjdk-amd64}/bin:$PATH MAXMEM=4G
S=$1; shift
${GHIDRA:?set GHIDRA to the Ghidra install}/support/analyzeHeadless ${GHPROJ:-$HOME/ghproj} kpc -process ${PROG:-d3d.ren} -noanalysis -scriptPath $(dirname "$0") -postScript $S "$@" 2>&1 | grep -vE "^(INFO|WARN).*(HeadlessAnalyzer|Picked up|SCRIPT:)|Picked up|JAVA_HOME" | grep -E "Decomp|ApplyNames|Dump|OK |NOFUNC|ERR|Exception|error|>" | head -${LINES_MAX:-80}
