#!/bin/sh
cd ./android-project
./gradlew assembleDebug -PBUILD_WITH_CMAKE=true
cd -