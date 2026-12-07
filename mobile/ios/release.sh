#!/bin/sh
# Archive MyFiles for iOS and upload it to App Store Connect (TestFlight).
#   TEAM_ID=XXXXXXXXXX BUILD=2 ./ios/release.sh        (run from mobile/)
# TEAM_ID is Treant's Apple Developer team. BUILD must be higher than every build already uploaded.
set -eu
: "${TEAM_ID:?set TEAM_ID to the Apple Developer team ID}"
: "${BUILD:?set BUILD to a build number higher than the last upload}"
cd "$(dirname "$0")/.."
cmake -S . -B build-appstore -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0 \
  -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DMYFILES_BUNDLE_ID=com.treantlabs.myfiles -DMYFILES_TEAM_ID="$TEAM_ID" -DMYFILES_BUILD_NUMBER="$BUILD"
xcodebuild -project build-appstore/MyFiles.xcodeproj -scheme MyFiles -configuration Release \
  -destination 'generic/platform=iOS' -archivePath build-appstore/MyFiles.xcarchive \
  -allowProvisioningUpdates archive
xcodebuild -exportArchive -archivePath build-appstore/MyFiles.xcarchive \
  -exportOptionsPlist ios/ExportOptions.plist -exportPath build-appstore/export -allowProvisioningUpdates
echo "Uploaded build $BUILD. It shows up in App Store Connect > TestFlight after processing."
