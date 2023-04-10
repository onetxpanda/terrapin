#!/bin/bash

export CMAKE_BUILD_TYPE=Debug

if [[ "x${DESTDIR}" == "x" ]];
then
export DESTDIR="/usr/local"
fi

$(pwd)/build.sh

systemctl daemon-reload

systemctl stop terrapin

cp -a $(pwd)/cmakebuild/${CMAKE_BUILD_TYPE}/terrapin ${DESTDIR}/bin/ || exit 1

systemctl start terrapin
