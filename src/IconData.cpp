#include "IconData.h"

#include <QHash>
#include <QString>

// Vector icon bodies (24x24 viewBox). COLOR and ALPHA tokens are replaced at render time.
const QHash<QString, QString> &iconSvgBodies() {
    static const QHash<QString, QString> bodies = {
        { "music",
          R"(<path d="M9 18V5l12-2v13" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
             <circle cx="6" cy="18" r="3" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <circle cx="18" cy="16" r="3" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>)" },

        { "heart",
          R"(<path d="M19 14c1.49-1.46 3-3.21 3-5.5A5.5 5.5 0 0 0 16.5 3c-1.76 0-3 .5-4.5 2-1.5-1.5-2.74-2-4.5-2A5.5 5.5 0 0 0 2 8.5c0 2.3 1.5 4.05 3 5.5l7 7Z" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>)" },

        { "heart-filled",
          R"(<path d="M19 14c1.49-1.46 3-3.21 3-5.5A5.5 5.5 0 0 0 16.5 3c-1.76 0-3 .5-4.5 2-1.5-1.5-2.74-2-4.5-2A5.5 5.5 0 0 0 2 8.5c0 2.3 1.5 4.05 3 5.5l7 7Z" fill="COLOR" fill-opacity="ALPHA" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="1.5" stroke-linejoin="round"/>)" },

        { "activity",
          R"(<path d="M2 12h3l2-6 4 12 3-8 2 4h6" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>)" },

        { "bar-chart",
          R"(<line x1="5" y1="20" x2="5" y2="12" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.4" stroke-linecap="round"/>
             <line x1="10" y1="20" x2="10" y2="5" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.4" stroke-linecap="round"/>
             <line x1="15" y1="20" x2="15" y2="9" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.4" stroke-linecap="round"/>
             <line x1="20" y1="20" x2="20" y2="14" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.4" stroke-linecap="round"/>)" },

        { "waves",
          R"(<line x1="4" y1="9" x2="4" y2="15" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.3" stroke-linecap="round"/>
             <line x1="8" y1="6" x2="8" y2="18" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.3" stroke-linecap="round"/>
             <line x1="12" y1="3" x2="12" y2="21" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.3" stroke-linecap="round"/>
             <line x1="16" y1="6" x2="16" y2="18" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.3" stroke-linecap="round"/>
             <line x1="20" y1="9" x2="20" y2="15" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.3" stroke-linecap="round"/>)" },

        { "disc",
          R"(<circle cx="12" cy="12" r="9" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <circle cx="12" cy="12" r="3" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>)" },

        { "sparkles",
          R"(<path d="M12 3l1.9 5.1L19 10l-5.1 1.9L12 17l-1.9-5.1L5 10l5.1-1.9L12 3z" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="1.9" stroke-linejoin="round"/>
             <path d="M19 16l.8 2.2L22 19l-2.2.8L19 22l-.8-2.2L16 19l2.2-.8L19 16z" fill="COLOR" fill-opacity="ALPHA"/>
             <path d="M5 3l.6 1.4L7 5l-1.4.6L5 7l-.6-1.4L3 5l1.4-.6L5 3z" fill="COLOR" fill-opacity="ALPHA"/>)" },

        { "sunset",
          R"(<path d="M3 16h18" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <path d="M6 20h12" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <path d="M6 16a6 6 0 0 1 12 0" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <line x1="12" y1="4" x2="12" y2="7" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="4.9" y1="8.9" x2="7.1" y2="11.1" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="19.1" y1="8.9" x2="16.9" y2="11.1" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>)" },

        { "list-music",
          R"(<path d="M21 15V6" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <path d="M18.5 18a2.5 2.5 0 1 0 0-5 2.5 2.5 0 0 0 0 5Z" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <path d="M12 12H3" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <path d="M16 6H3" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <path d="M12 18H3" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>)" },

        { "settings",
          R"(<circle cx="12" cy="12" r="3" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 1 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 1 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 1 1-2.83-2.83l.06-.06A1.65 1.65 0 0 0 4.68 15a1.65 1.65 0 0 0-1.51-1H3a2 2 0 1 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 1 1 2.83-2.83l.06.06A1.65 1.65 0 0 0 9 4.68a1.65 1.65 0 0 0 1-1.51V3a2 2 0 1 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 1 1 2.83 2.83l-.06.06A1.65 1.65 0 0 0 19.4 9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 1 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1Z" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round"/>)" },

        { "plus",
          R"(<line x1="12" y1="5" x2="12" y2="19" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.2" stroke-linecap="round"/>
             <line x1="5" y1="12" x2="19" y2="12" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.2" stroke-linecap="round"/>)" },

        { "x",
          R"(<line x1="18" y1="6" x2="6" y2="18" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.2" stroke-linecap="round"/>
             <line x1="6" y1="6" x2="18" y2="18" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.2" stroke-linecap="round"/>)" },

        { "trash",
          R"(<path d="M3 6h18" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <path d="M8 6V4a2 2 0 0 1 2-2h4a2 2 0 0 1 2 2v2" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <path d="M19 6l-1 14a2 2 0 0 1-2 2H8a2 2 0 0 1-2-2L5 6" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>)" },

        { "play",
          R"(<polygon points="6,4 20,12 6,20" fill="COLOR" fill-opacity="ALPHA" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="1.5" stroke-linejoin="round"/>)" },

        { "pause",
          R"(<rect x="6" y="4" width="4" height="16" rx="1.2" fill="COLOR" fill-opacity="ALPHA"/>
             <rect x="14" y="4" width="4" height="16" rx="1.2" fill="COLOR" fill-opacity="ALPHA"/>)" },

        { "skip-back",
          R"(<polygon points="19,20 9,12 19,4" fill="COLOR" fill-opacity="ALPHA" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="1.5" stroke-linejoin="round"/>
             <line x1="5" y1="5" x2="5" y2="19" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.4" stroke-linecap="round"/>)" },

        { "skip-forward",
          R"(<polygon points="5,4 15,12 5,20" fill="COLOR" fill-opacity="ALPHA" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="1.5" stroke-linejoin="round"/>
             <line x1="19" y1="5" x2="19" y2="19" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.4" stroke-linecap="round"/>)" },

        { "shuffle",
          R"(<polyline points="16,3 21,3 21,8" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
             <line x1="4" y1="20" x2="21" y2="3" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <polyline points="21,16 21,21 16,21" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
             <line x1="15" y1="15" x2="21" y2="21" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="4" y1="4" x2="9" y2="9" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>)" },

        { "repeat",
          R"(<polyline points="17,1 21,5 17,9" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
             <path d="M3 11V9a4 4 0 0 1 4-4h14" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <polyline points="7,23 3,19 7,15" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
             <path d="M21 13v2a4 4 0 0 1-4 4H3" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>)" },

        { "repeat-1",
          R"(<polyline points="17,1 21,5 17,9" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
             <path d="M3 11V9a4 4 0 0 1 4-4h14" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <polyline points="7,23 3,19 7,15" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
             <path d="M21 13v2a4 4 0 0 1-4 4H3" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <path d="M11 10h1v5" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>)" },

        { "volume-2",
          R"(<polygon points="11,5 6,9 2,9 2,15 6,15 11,19" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linejoin="round"/>
             <path d="M15.54 8.46a5 5 0 0 1 0 7.07" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <path d="M19.07 4.93a10 10 0 0 1 0 14.14" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>)" },

        { "volume-1",
          R"(<polygon points="11,5 6,9 2,9 2,15 6,15 11,19" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linejoin="round"/>
             <path d="M15.54 8.46a5 5 0 0 1 0 7.07" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>)" },

        { "volume-x",
          R"(<polygon points="11,5 6,9 2,9 2,15 6,15 11,19" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linejoin="round"/>
             <line x1="22" y1="9" x2="16" y2="15" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="16" y1="9" x2="22" y2="15" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>)" },

        { "search",
          R"(<circle cx="11" cy="11" r="7" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <line x1="21" y1="21" x2="16.65" y2="16.65" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.2" stroke-linecap="round"/>)" },

        { "more-horizontal",
          R"(<circle cx="5" cy="12" r="1.8" fill="COLOR" fill-opacity="ALPHA"/>
             <circle cx="12" cy="12" r="1.8" fill="COLOR" fill-opacity="ALPHA"/>
             <circle cx="19" cy="12" r="1.8" fill="COLOR" fill-opacity="ALPHA"/>)" },

        { "folder",
          R"(<path d="M22 19a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h5l2 3h9a2 2 0 0 1 2 2z" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>)" },

        { "refresh",
          R"(<polyline points="23,4 23,10 17,10" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
             <path d="M20.49 15a9 9 0 1 1-2.12-9.36L23 10" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>)" },

        { "image",
          R"(<rect x="3" y="3" width="18" height="18" rx="2.5" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <circle cx="8.5" cy="8.5" r="1.5" fill="COLOR" fill-opacity="ALPHA"/>
             <polyline points="21,15 16,10 5,21" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>)" },

        { "panel-left-close",
          R"(<rect x="3" y="3" width="18" height="18" rx="2.5" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <line x1="9" y1="3" x2="9" y2="21" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <polyline points="16,15 13,12 16,9" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>)" },

        { "panel-left-open",
          R"(<rect x="3" y="3" width="18" height="18" rx="2.5" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <line x1="9" y1="3" x2="9" y2="21" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <polyline points="14,9 17,12 14,15" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>)" },

        { "minimize-2",
          R"(<polyline points="4,14 10,14 10,20" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
             <polyline points="20,10 14,10 14,4" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
             <line x1="14" y1="10" x2="21" y2="3" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="3" y1="21" x2="10" y2="14" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>)" },

        { "maximize-2",
          R"(<polyline points="15,3 21,3 21,9" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
             <polyline points="9,21 3,21 3,15" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
             <line x1="21" y1="3" x2="14" y2="10" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="3" y1="21" x2="10" y2="14" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>)" },

        { "pin",
          R"(<path d="M12 17v5" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <path d="M9 10.76a2 2 0 0 1-1.11 1.79l-1.78.9A2 2 0 0 0 5 15.24V17h14v-1.76a2 2 0 0 0-1.11-1.79l-1.78-.9A2 2 0 0 1 15 10.76V6a1 1 0 0 1 1-1h1V3H7v2h1a1 1 0 0 1 1 1z" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="1.9" stroke-linejoin="round"/>)" },

        { "eye",
          R"(<path d="M2 12s3.5-7 10-7 10 7 10 7-3.5 7-10 7-10-7-10-7Z" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linejoin="round"/>
             <circle cx="12" cy="12" r="3" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>)" },

        { "eye-off",
          R"(<path d="M17.94 17.94A10.1 10.1 0 0 1 12 19c-6.5 0-10-7-10-7a18.5 18.5 0 0 1 5.06-5.94" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <path d="M9.9 5.2A10.1 10.1 0 0 1 12 5c6.5 0 10 7 10 7a18.4 18.4 0 0 1-2.16 3.19" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="2" y1="2" x2="22" y2="22" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>)" },

        { "sliders",
          R"(<line x1="4" y1="21" x2="4" y2="14" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="4" y1="10" x2="4" y2="3" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="12" y1="21" x2="12" y2="12" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="12" y1="8" x2="12" y2="3" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="20" y1="21" x2="20" y2="16" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="20" y1="12" x2="20" y2="3" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="1" y1="14" x2="7" y2="14" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="9" y1="8" x2="15" y2="8" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="17" y1="16" x2="23" y2="16" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>)" },

        { "palette",
          R"(<circle cx="13.5" cy="6.5" r="1.2" fill="COLOR" fill-opacity="ALPHA"/>
             <circle cx="17.5" cy="10.5" r="1.2" fill="COLOR" fill-opacity="ALPHA"/>
             <circle cx="8.5" cy="7.5" r="1.2" fill="COLOR" fill-opacity="ALPHA"/>
             <circle cx="6.5" cy="12.5" r="1.2" fill="COLOR" fill-opacity="ALPHA"/>
             <path d="M12 2C6.5 2 2 6.5 2 12s4.5 10 10 10c.93 0 1.5-.75 1.5-1.5 0-.39-.15-.74-.39-1.01-.23-.26-.38-.61-.38-.99 0-.83.67-1.5 1.5-1.5H16c3.31 0 6-2.69 6-6 0-4.96-4.49-9-10-9z" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linejoin="round"/>)" },

        { "monitor",
          R"(<rect x="2" y="3" width="20" height="14" rx="2" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <line x1="8" y1="21" x2="16" y2="21" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="12" y1="17" x2="12" y2="21" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>)" },

        { "arrow-up",
          R"(<line x1="12" y1="19" x2="12" y2="5" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.2" stroke-linecap="round"/>
             <polyline points="6,11 12,5 18,11" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"/>)" },

        { "arrow-down",
          R"(<line x1="12" y1="5" x2="12" y2="19" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.2" stroke-linecap="round"/>
             <polyline points="18,13 12,19 6,13" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"/>)" },

        { "upload",
          R"(<path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
             <polyline points="17,8 12,3 7,8" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
             <line x1="12" y1="3" x2="12" y2="15" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>)" },

        { "clock",
          R"(<circle cx="12" cy="12" r="9" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <polyline points="12,7 12,12 15.5,14" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>)" },

        { "chevron-down",
          R"(<polyline points="6,9 12,15 18,9" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"/>)" },

        { "chevron-right",
          R"(<polyline points="9,6 15,12 9,18" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"/>)" },

        { "layers",
          R"(<polygon points="12,2 2,7 12,12 22,7" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linejoin="round"/>
             <polyline points="2,12 12,17 22,12" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
             <polyline points="2,17 12,22 22,17" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>)" },

        { "zap",
          R"(<polygon points="13,2 3,14 12,14 11,22 21,10 12,10" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linejoin="round"/>)" },

        { "grid",
          R"(<rect x="3" y="3" width="7" height="7" rx="1.5" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <rect x="14" y="3" width="7" height="7" rx="1.5" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <rect x="3" y="14" width="7" height="7" rx="1.5" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <rect x="14" y="14" width="7" height="7" rx="1.5" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>)" },

        { "check",
          R"(<polyline points="20,6 9,17 4,12" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round"/>)" },

        { "radio",
          R"(<circle cx="12" cy="12" r="2" fill="COLOR" fill-opacity="ALPHA"/>
             <path d="M16.24 7.76a6 6 0 0 1 0 8.49" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <path d="M7.76 16.24a6 6 0 0 1 0-8.49" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <path d="M19.07 4.93a10 10 0 0 1 0 14.14" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <path d="M4.93 19.07a10 10 0 0 1 0-14.14" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>)" },

        { "orbit",
          R"SVG(<circle cx="12" cy="12" r="3" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <ellipse cx="12" cy="12" rx="10" ry="4.5" transform="rotate(-28 12 12)" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="1.8"/>
             <circle cx="20" cy="7" r="1.6" fill="COLOR" fill-opacity="ALPHA"/>)SVG" },

        { "sun",
          R"(<circle cx="12" cy="12" r="4" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <line x1="12" y1="2" x2="12" y2="4.5" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="12" y1="19.5" x2="12" y2="22" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="2" y1="12" x2="4.5" y2="12" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="19.5" y1="12" x2="22" y2="12" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="4.9" y1="4.9" x2="6.7" y2="6.7" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="17.3" y1="17.3" x2="19.1" y2="19.1" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="4.9" y1="19.1" x2="6.7" y2="17.3" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <line x1="17.3" y1="6.7" x2="19.1" y2="4.9" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>)" },

        { "win-min",
          R"(<line x1="5" y1="12" x2="19" y2="12" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>)" },

        { "win-max",
          R"(<rect x="5" y="5" width="14" height="14" rx="2.6" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>)" },

        { "win-restore",
          R"(<rect x="8" y="8" width="12" height="12" rx="2.4" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <path d="M16 8V6.4A2.4 2.4 0 0 0 13.6 4H6.4A2.4 2.4 0 0 0 4 6.4V13.6A2.4 2.4 0 0 0 6.4 16H8" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>)" },

        { "pip",
          R"(<rect x="3" y="5" width="18" height="14" rx="3.2" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <rect x="11.5" y="11" width="7" height="4.6" rx="1.3" fill="COLOR" fill-opacity="ALPHA"/>)" },

        { "edit",
          R"(<path d="M12 20h9" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
             <path d="M16.5 3.5a2.121 2.121 0 0 1 3 3L7 19l-4 1 1-4L16.5 3.5z" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>)" },

        { "info",
          R"(<circle cx="12" cy="12" r="9.5" fill="none" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2"/>
             <line x1="12" y1="16" x2="12" y2="11.5" stroke="COLOR" stroke-opacity="ALPHA" stroke-width="2" stroke-linecap="round"/>
             <circle cx="12" cy="8" r="1.15" fill="COLOR" fill-opacity="ALPHA"/>)" }
    };
    return bodies;
}
