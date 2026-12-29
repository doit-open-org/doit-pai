#!/bin/sh
cd ./android-project
./gradlew assembleRelease -PBUILD_WITH_CMAKE=true
cd -