#!/bin/bash
set -e

export CMAKE_BUILD_TYPE="${CMAKE_BUILD_TYPE:-Release}"

if [[ "x${DESTDIR}" == "x" ]];
then
export DESTDIR="/usr/local"
fi

"$(pwd)/build.sh"

sudo systemctl daemon-reload

sudo systemctl stop terrapin

sudo cp -a "$(pwd)/cmakebuild/${CMAKE_BUILD_TYPE}/terrapin" "${DESTDIR}/bin/"

sudo chown terrapin:terrapin "${DESTDIR}/bin/terrapin"
sudo chown -R terrapin:terrapin /var/lib/terrapin

sudo systemctl start terrapin
