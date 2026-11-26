# README hero

The main README image is [thinksmart-home-hero.png](screenshots/thinksmart-home-hero.png).
It was generated on 2026-11-26 using the built-in image generation tool, with
[assistant.png](screenshots/assistant.png) as the screen and palette reference.
The device is a generated product illustration; its screen is a generated
reproduction of the demo UI, not a pixel-exact screenshot. Marketing copy was
checked against the README module descriptions. No device connection, live
voice session or microphone test was used.

Hardware appearance was checked against the [Lenovo ThinkSmart View reference](https://psref.lenovo.com/syspool/Sys/PDF/ThinkSmart/ThinkSmart_View/ThinkSmart_View_Spec.PDF).
No third-party product photograph is bundled. Product names and marks remain
their owners' trademarks.

The original [landscape dashboard screenshot](screenshots/home-landscape.png)
remains available. To restore it as the main README image, point the first
README image at that file and restore the screenshot-only caption.

## Generation prompt

The input image was `docs/screenshots/assistant.png`.

```text
Use case: ads-marketing / product-mockup
Asset type: main GitHub README hero image for the open-source ThinkSmart Home project.
Create a polished, premium product-page infographic, wide landscape 16:9, preferably 2400x1350 or similarly crisp. Sophisticated restrained editorial typography, clean composition, highly legible text, dark evergreen background #0d1b16 with subtle warm olive ambient light, ivory white and pale lime accents inspired by the attached UI screenshot. No decorative clutter.

Input image 1 is the ACTUAL application AI/voice assistant page, provided as supporting screen content and palette reference. Preserve its visible UI design, proportions, lime glowing wireform orb, text, and controls faithfully on the device display; do not invent a new AI interface. Show the WHOLE screenshot on the screen including top clock/navigation and bottom radio controls, correctly scaled at 16:10.

Subject: a photorealistic studio product illustration of the ORIGINAL Lenovo ThinkSmart View 8-inch desktop smart display, not a generic tablet, not the 27-inch Plus model. Landscape device, wide squat horizontal body, black charcoal rounded housing, integrated vertical dark woven speaker grille at the LEFT occupying approximately 18% of the front width, small subtle ThinkSmart wordmark low on that speaker section, the 16:10 touchscreen to the right with black bezel, small front camera / privacy shutter on the upper-right bezel, self-supporting thick curved wedge back/foot. The overall front proportions about 1.85:1. No pedestal stand, no separate soundbar, no floating tablet. Near-front three-quarter camera, very slight perspective only so screen stays readable. Soft realistic shadow on dark studio ground, subtle edge lighting separates black device from backdrop. It should look plausible, tangible, and carefully lit. Device is the main hero, about 60% of image width, no added props.

Composition: generous breathing space. Small uppercase project kicker upper left. Large two-line headline at upper left above device. Device large across left/lower center. Right column of four elegant neatly aligned feature groups, separated by fine rules, with modest simple thin line icons. Do not put text or callout connectors over the screen. Bottom thin footer with platform and flexibility summary.

Render ONLY this exact marketing copy, with this hierarchy:
Kicker: "THINKSMART HOME"
Main headline, two lines: "A new life for your" / "ThinkSmart View."
Subtitle beneath headline: "Your AI companion. Your home dashboard."
Right feature group 1 heading: "Talk naturally"
Body: "AI voice assistant, local wake word" / "and personalised conversations."
Right feature group 2 heading: "Listen & watch"
Body: "Radio, audiobooks, music," / "films and private video calls."
Right feature group 3 heading: "Make every day easier"
Body: "Weather, news, recipes, notes," / "timers, markets and chess."
Right feature group 4 heading: "Make it yours"
Body: "Choose modules, arrange widgets" / "and customise native touch themes."
Bottom footer left: "DEBIAN + QT QUICK"
Bottom footer center: "LANDSCAPE OR PORTRAIT"
Bottom footer right: "OPEN SOURCE"
Tiny but legible caption under device: "Product illustration · Demo screen"

On-device text must follow the reference screenshot instead of this marketing copy. Keep text sharp, accurate, simple sans-serif, beautifully spaced, never cramped. Avoid invented capabilities, Home Assistant branding, cloud privacy claims, 'fully offline' claims, sale buttons, price tags, watermarks, extraneous logos, duplicate devices, human hands or people. Professional open-source project hero rather than a busy advertisement.
```
