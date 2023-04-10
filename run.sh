#!/bin/bash

export CMAKE_BUILD_TYPE=Debug 

$(pwd)/build.sh && $(pwd)/cmakebuild/${CMAKE_BUILD_TYPE}/terrapin
