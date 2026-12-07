#ifndef MYFILES_BRAND_H
#define MYFILES_BRAND_H

/* Publisher, sponsor and donation links (Settings > About). Kept in one place, like designElectronics. */
#define MYFILES_PUBLISHER   "Treant Labs"
#define MYFILES_SPONSOR_URL "https://treantlabs.com"
#define MYFILES_PRIVACY_URL "https://treantlabs.com/privacy.html"
#define MYFILES_WEBSITE_URL "https://rorretbolt.github.io/MyFiles/"
#define MYFILES_SUPPORT_EMAIL "hello@treantlabs.com"
#define MYFILES_DONATE_URL  "https://razorpay.me/@treant"

/* The App Store and Google Play do not allow linking out to pay the developer (Apple 3.1.1, Play
 * payments policy), so the Donate button is only in desktop builds. Store builds keep the sponsor line. */
#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_ANDROID)
#define MYFILES_SHOW_DONATE 0
#else
#define MYFILES_SHOW_DONATE 1
#endif

#endif
