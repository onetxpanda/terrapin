#!/bin/bash

#export LD_LIBRARY_PATH="$LD_LIBRARY_PATH:/usr/local/lib/aarch64-linux-gnu/:/opt/Qt/5.17.7/lib"

if [[ "x${CMAKE_BUILD_TYPE}" == "x" ]];
then
CMAKE_BUILD_TYPE="Debug"
fi

$(pwd)/build.sh && gdb -ex run $(pwd)/cmakebuild/${CMAKE_BUILD_TYPE}/terrapin
