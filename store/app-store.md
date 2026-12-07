# App Store Connect: MyFiles

| Field | Value |
|---|---|
| Name (30) | MyFiles: Paper Document Finder |
| Subtitle (30) | Scan, number, find any paper |
| Bundle ID | com.treantlabs.myfiles |
| SKU | treant-myfiles |
| Primary category | Productivity |
| Secondary category | Utilities |
| Price | Free, no in-app purchases |
| Age rating | 4+ (no objectionable content) |
| Copyright | © 2026 Treant Private Limited |
| Support URL | https://rorretbolt.github.io/MyFiles/ |
| Marketing URL | https://treantlabs.com |
| Privacy policy URL | https://treantlabs.com/privacy.html |

## Promotional text (170)

Number your envelopes and box files, scan the papers inside, and search later to find exactly which file holds the original. Works offline.

## Description

Where did you put that insurance policy? MyFiles tells you which envelope it's in.

Give every envelope, folder or box file a number, like F-0042. Write it by hand or print a QR label from the app. Scan the papers that go inside. MyFiles reads every page on your phone, so later you can search for a word ("electricity", "policy 2026", a consumer number) and see straight away which numbered file holds the paper.

• Document scanner with edge detection; all pages of a document become one PDF you can view, share or print
• Text recognition on the device, including handwritten file numbers
• Full-text search over titles, tags and the text of every page
• Scan the label on an envelope to open that file
• Printable QR labels
• Works offline. No account needed
• Encrypted backup in one file: send it to yourself by mail, WhatsApp, Google Drive or Dropbox, and restore it on any phone
• Optional sync between your devices through your own MyFiles server

Your documents stay on your phone. Nothing is sent anywhere unless you sign in to a sync server.

MyFiles is made by Treant Labs.

## Keywords (100)

document,scanner,paper,files,organizer,envelope,search,ocr,pdf,receipts,bills,backup,label,qr

## What's new (1.0.0)

First release.

## App Privacy ("nutrition label")

Data used to track you: **No**.

Data linked to you, only if the user signs in to a sync server:

| Type | Purpose |
|---|---|
| Contact info > Email address | App functionality (account) |
| User content > Photos or videos (document scans) | App functionality (sync) |
| User content > Other user content (document titles, text) | App functionality (sync and search) |

No analytics, crash reporting or ads SDKs. Encrypted backups go only where the user sends them through the share sheet; Treant never receives them, so they are not "collected". Keep this in step with `mobile/ios/PrivacyInfo.xcprivacy`.

## Export compliance

Encrypted backups use the app's own standard cryptography (Monocypher: Argon2id and XChaCha20-Poly1305), so `ITSAppUsesNonExemptEncryption` is **true** and App Store Connect asks the export questions on the first upload. The usual answers for this kind of app:

- Uses encryption: **Yes**. Standard algorithms, not proprietary. Not via Apple's OS alone.
- The encryption protects the user's own data and the app is sold to the general public (mass market), so it is eligible for the exemption. Apple then asks for no documents for most countries.
- France requires its own encryption declaration (ANSSI) before distributing there. Either file it or leave France out of the territories at first.

Confirm these answers yourself: export classification is the publisher's legal responsibility. Once Apple approves, put the `ITSEncryptionExportComplianceCode` it gives you into Info.plist so later uploads don't ask again.

## App Review notes (fill in before submitting)

MyFiles works fully offline without an account: create a file (New file), scan a document into it, then search for a word from the page.

Sync is optional. To test it: Settings > Server `https://<demo server>`, Email `review@treantlabs.com`, Password `<demo password>`, then Sign in. Settings > Delete account deletes the account and its server data.

Sign-in is with email and password on the user's own server, so Sign in with Apple is not required (guideline 4.8 applies to third-party login services).
