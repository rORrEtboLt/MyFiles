# Store launch: MyFiles by Treant Labs

Publisher: **Treant Private Limited** (Treant Labs). App ID on both stores: `com.treantlabs.myfiles`.
Version **1.0.0** is set in `mobile/CMakeLists.txt` (`project(... VERSION ...)`) and `mobile/android/app/build.gradle` (`versionName`).

- [app-store.md](app-store.md): App Store Connect listing, privacy answers and review notes
- [google-play.md](google-play.md): Play Console listing, Data safety and content rating answers

## Already done in the code

- [x] Bundle / application ID `com.treantlabs.myfiles` (iOS, Android, SDL app metadata)
- [x] Version 1.0.0; build number from `-DMYFILES_BUILD_NUMBER` (iOS) and `versionCode` (Android)
- [x] Sign-in screen has **Delete account** (Apple 5.1.1(v), Play account deletion policy): `DELETE /api/account` removes the user, their rows and their scans on the server
- [x] iOS privacy manifest `mobile/ios/PrivacyInfo.xcprivacy` (no tracking; email, photos and user content collected only for sync)
- [x] `ITSAppUsesNonExemptEncryption = true` because backups are encrypted by the app (export answers in [app-store.md](app-store.md#export-compliance)); copyright line, camera/photo usage strings
- [x] Settings > About: version, "Sponsored by Treant Labs", treantlabs.com, privacy policy
- [x] Donate link only in desktop builds. Apple (3.1.1) and Google Play do not allow a link out to pay the developer, so store builds don't show it. The website and README carry it.
- [x] Encrypted backup (Settings > Backup & restore): one `.myfilesbackup` file shared through the share sheet (mail, WhatsApp, Drive, Dropbox), restored by picking it or, on iPhone, by tapping it in Mail or WhatsApp
- [x] Android: targetSdk 36, 16 KB page-size support, release signing from `keystore.properties`, native debug symbols
- [x] iOS: `mobile/ios/release.sh` archives and uploads to App Store Connect

## Still to do (needs you)

1. **Developer accounts in Treant's name.** Apple Developer Program as an organisation (needs the D-U-N-S number for Treant Private Limited). Google Play Console as an organisation (D-U-N-S number, and testing rules for new personal accounts don't apply to organisations).
2. **Hosted sync server.** Sign-in asks for a server URL. Reviewers need a working one plus a demo account (see review notes), or they may reject the app as incomplete. Either run one at e.g. `https://files.treantlabs.com` and prefill it, or tell reviewers that sync is optional and self-hosted.
3. **App name.** "MyFiles" / "My Files" is probably taken on both stores. Store name suggestion: **MyFiles: Paper Document Finder** (30 chars). The home-screen name stays "MyFiles".
4. **Privacy policy.** A MyFiles section (what sync stores, how to delete the account) is ready on the `myfiles-app-store` branch of the treantlabs.com repo. It becomes https://treantlabs.com/privacy.html#myfiles once merged. Merge it before submitting.
5. **Screenshots.** iPhone 6.9" (1320×2868) and, because the app runs on iPad, 13" iPad (2064×2752). Play: at least 2 phone screenshots and a 1024×500 feature graphic. `docs/img/*.webp` show the screens to capture.
6. **Android first build.** It has never been compiled (this Mac has no Android SDK). Install Android Studio, NDK 27 and CMake 3.31, then `./gradlew bundleRelease`. Test the scanner on a real phone.
7. **Upload.** iOS: `cd mobile && TEAM_ID=<Treant team> BUILD=1 ./ios/release.sh`, then TestFlight, then submit. Android: create the upload key (`android/keystore.properties.example`), `./gradlew bundleRelease`, upload `app/build/outputs/bundle/release/app-release.aab` to internal testing, then production.

Installing the new bundle ID on a phone that has the old development build (`com.nesarahippla.myfiles`) gives a second, empty app. Sync from a server, or keep the old app until you've moved the data.
