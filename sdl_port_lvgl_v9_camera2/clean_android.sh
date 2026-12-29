#!/bin/sh
cd ./android-project
./gradlew clean
rm -rf app/.cxx
rm -rf build
cd -