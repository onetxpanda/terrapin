#!/bin/bash

set -e

# use for custom Qt builds, not generally necessary in Qt5
#export LD_LIBRARY_PATH="$LD_LIBRARY_PATH:/usr/local/lib/aarch64-linux-gnu/:/opt/Qt/5.17.7/lib"

if [[ "x${DESTDIR}" == "x" ]];
then
export DESTDIR="/usr/local"
fi

if [[ "x${CMAKE_BUILD_TYPE}" == "x" ]];
then
CMAKE_BUILD_TYPE="Debug"
fi

echo "${CMAKE_BUILD_TYPE} build"

export CLAZY_CHECKS="qt6-deprecated-api-fixes,qt6-header-fixes,qt6-qhash-signature,qt6-qlatin1stringchar-to-u,qt6-fwd-fixes,missing-qobject-macro"
export CLAZY_IGNORE_DIRS=.*lib.*

#pushd lib/ble_bridge_rs
#export RUSTFLAGS="--print=native-static-libs"
#if [[ ${CMAKE_BUILD_TYPE} == "Release" ]];
#then
#cargo build --release
#else
#cargo build
#fi
#popd

mkdir -p $(pwd)/cmakebuild/${CMAKE_BUILD_TYPE}

echo "generating"

cmake . -DCMAKE_CXX_COMPILER=clazy -DCMAKE_VERBOSE_MAKEFILE=ON -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE} -B$(pwd)/cmakebuild/${CMAKE_BUILD_TYPE} -GNinja

echo "building"

cmake --build $(pwd)/cmakebuild/${CMAKE_BUILD_TYPE} --config ${CMAKE_BUILD_TYPE}
