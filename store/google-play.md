# Google Play Console: MyFiles

| Field | Value |
|---|---|
| App name (30) | MyFiles: Paper Document Finder |
| Package | com.treantlabs.myfiles |
| Category | Productivity |
| Price | Free; no ads; no in-app purchases |
| Developer | Treant Private Limited |
| Contact email | hello@treantlabs.com |
| Website | https://treantlabs.com |
| Privacy policy | https://treantlabs.com/privacy.html |

## Short description (80)

Number your envelopes, scan the papers inside, search to find any document.

## Full description

Use the App Store description in [app-store.md](app-store.md). On Android, handwriting recognition is weaker than on iPhone, so recommend printed QR labels.

## Data safety

- Data collected: **Yes**, only when the user signs in to a sync server
  - Personal info > Email address: collected, required for an account, purpose *Account management*
  - Photos and videos > Photos (document scans): collected, optional, purpose *App functionality*
  - Files and docs (document titles and text): collected, optional, purpose *App functionality*
- Data shared with third parties: **No**
- Encrypted in transit: **Yes** (when the server uses HTTPS; the hosted server must)
- Users can request deletion: **Yes**, in the app (Settings > Delete account) or by emailing hello@treantlabs.com
- Account deletion URL (required because the app creates accounts): https://treantlabs.com/privacy.html#myfiles

On-device text recognition (ML Kit) and the document scanner (Google Play services) process images on the phone. Google's SDKs may send diagnostics to Google; declare them as Google's SDK guidance requires.

Encrypted backups are shared by the user to apps they choose; MyFiles and Treant never receive them, so they are not "collected" data.

## Content rating (IARC)

Utility/productivity, no user-to-user interaction, no violence or mature content: rated Everyone / 3+.

## Target audience

18+ (adults managing household documents). Not designed for children.

## App access (for review)

All features work without an account. Optional sync: give the reviewer the demo server URL and login as in the App Store review notes.

## Release

1. Internal testing track first (Treant team), then closed testing, then production.
2. Opt in to Play App Signing; upload `app-release.aab` signed with the upload key.
