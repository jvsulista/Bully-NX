# V0.125 — HAL input and memory budget qualification
Preserve APK and OBBs, replace only NRO. If the original UI becomes visible, move the pointer using stick/D-pad or touch and activate an original button with A/B or a touch. Do not enter credentials into the incomplete interface. This is not a playable build. Report both logs and screenshots, especially [hal-render], [hal-input], [hal-loop], [hal-http]. Real HTTP/TLS, text entry, full Canvas layout and 3D gameplay remain incomplete.

V0.125 delivers original attached-window notifications, preserves visibility and transition state, fixes redraw after last root removal and limits per-runnable log flushing. Inspect [hal-view] original attachment delivered and [hal-render] actual HAL frame. Black screen cause is not yet confirmed.

V0.126: retained views now use the original affine transformation, including local-to-parent composition, with transformed clipping bounds and inverse hit testing. An unclipped parent no longer prevents all its children from drawing when its own rectangle is outside the screen. New [hal-geometry] logs identify the root/child geometry when nothing is visible. No artificial progress or network success is generated. Actual 3D handoff and HTTP transport remain unverified.

V0.127 corrects the original andScreen right-edge X coordinate and preserves attached child views when the inner screen is cleaned. A host unit test covers the screen origin convention, affine composition and inverse. Loading-layout inflation, real HTTP and gameplay still incomplete.

V0.128: hardware regression in V0.127 confirmed by root bounds (-1280,0,1280,720). Retained geometry uses native x again; loading-layout offset kept separately. Remove debug crosshair and redundant redraws on pointer movement; original button activation remains. Geometry snapshots on changes in visible count, limited to 12 per boot. This is a correction of a specific regression, not proof that the original post-Rockstar black screen is resolved.

V0.129: real asynchronous HTTPS GET/HEAD via pinned libnx32 SSL/socket APIs, with certificate/date/hostname verification and bounded response parsing. No POST, plaintext HTTP or redirects yet. Original callbacks receive actual responses or error. The Switch must validate this; send logs, especially [hal-http] and [hal-tree]. No gameplay or 3D handoff claimed.
