# Gallery

Every example of the upstream A2UI basic catalog
(`third_party/a2ui/catalogs/basic/v1/examples`), drawn by a2ui-lvgl on the
screen sizes ESP32 boards use. Each picture is the whole screen at 1:1
scale, rendered by the adapter on a host LVGL display with the built-in
Montserrat fonts; a device with the same resolution draws the same pixels.
Pictures are the ones the examples link to, inlined as `data:` URLs and
decoded by `DataUrlImageLoader`. Video and AudioPlayer have no
`MediaPlayer` here, so they show their poster or description above
disabled controls; [`examples/media_surface`](../examples/media_surface)
plays them on a board.

Regenerate with `make lvgl && uv run --with pillow tools/gallery.py --docs`.

## 240 x 320: 2.4" to 2.8" SPI displays

ILI9341 and ST7789 panels on an ESP32, ESP32-C3 or ESP32-S3, portrait: the smallest screen the library targets.

![Contact Card on a 240 x 320 screen](gallery/240x320-contact-card.png)

[`contact-card`](../third_party/a2ui/catalogs/basic/v1/examples/contact-card.json)

![Restaurant Card on a 240 x 320 screen](gallery/240x320-restaurant-card.png)

[`restaurant-card`](../third_party/a2ui/catalogs/basic/v1/examples/restaurant-card.json)

![Product Card on a 240 x 320 screen](gallery/240x320-product-card.png)

[`product-card`](../third_party/a2ui/catalogs/basic/v1/examples/product-card.json)

![Account Balance on a 240 x 320 screen](gallery/240x320-account-balance.png)

[`account-balance`](../third_party/a2ui/catalogs/basic/v1/examples/account-balance.json)

![Credit Card on a 240 x 320 screen](gallery/240x320-credit-card.png)

[`credit-card`](../third_party/a2ui/catalogs/basic/v1/examples/credit-card.json)

![Flight Status on a 240 x 320 screen](gallery/240x320-flight-status.png)

[`flight-status`](../third_party/a2ui/catalogs/basic/v1/examples/flight-status.json)

![Step Counter on a 240 x 320 screen](gallery/240x320-step-counter.png)

[`step-counter`](../third_party/a2ui/catalogs/basic/v1/examples/step-counter.json)

![Notification Permission on a 240 x 320 screen](gallery/240x320-notification-permission.png)

[`notification-permission`](../third_party/a2ui/catalogs/basic/v1/examples/notification-permission.json)

![Countdown Timer on a 240 x 320 screen](gallery/240x320-countdown-timer.png)

[`countdown-timer`](../third_party/a2ui/catalogs/basic/v1/examples/countdown-timer.json)

![Stats Card on a 240 x 320 screen](gallery/240x320-stats-card.png)

[`stats-card`](../third_party/a2ui/catalogs/basic/v1/examples/stats-card.json)

![ChildList Template Expansion on a 240 x 320 screen](gallery/240x320-child-list-template.png)

[`child-list-template`](../third_party/a2ui/catalogs/basic/v1/examples/child-list-template.json)

![Markdown Text Support on a 240 x 320 screen](gallery/240x320-markdown-text.png)

[`markdown-text`](../third_party/a2ui/catalogs/basic/v1/examples/markdown-text.json)

![Modal Sample on a 240 x 320 screen](gallery/240x320-modal.png)

[`modal`](../third_party/a2ui/catalogs/basic/v1/examples/modal.json)

![Simple Text on a 240 x 320 screen](gallery/240x320-scaffold-simple-text.png)

[`scaffold-simple-text`](../third_party/a2ui/catalogs/basic/v1/examples/scaffold-simple-text.json)

![Row Layout on a 240 x 320 screen](gallery/240x320-scaffold-row-layout.png)

[`scaffold-row-layout`](../third_party/a2ui/catalogs/basic/v1/examples/scaffold-row-layout.json)

## 320 x 480: 3.5" displays

ST7796 and ILI9488 panels, portrait, often with touch.

![Podcast Episode on a 320 x 480 screen](gallery/320x480-podcast-episode.png)

[`podcast-episode`](../third_party/a2ui/catalogs/basic/v1/examples/podcast-episode.json)

![Sports Player on a 320 x 480 screen](gallery/320x480-sports-player.png)

[`sports-player`](../third_party/a2ui/catalogs/basic/v1/examples/sports-player.json)

![Track List on a 320 x 480 screen](gallery/320x480-track-list.png)

[`track-list`](../third_party/a2ui/catalogs/basic/v1/examples/track-list.json)

![User Profile on a 320 x 480 screen](gallery/320x480-user-profile.png)

[`user-profile`](../third_party/a2ui/catalogs/basic/v1/examples/user-profile.json)

![Chat Message on a 320 x 480 screen](gallery/320x480-chat-message.png)

[`chat-message`](../third_party/a2ui/catalogs/basic/v1/examples/chat-message.json)

![Purchase Complete on a 320 x 480 screen](gallery/320x480-purchase-complete.png)

[`purchase-complete`](../third_party/a2ui/catalogs/basic/v1/examples/purchase-complete.json)

![Weather Current on a 320 x 480 screen](gallery/320x480-weather-current.png)

[`weather-current`](../third_party/a2ui/catalogs/basic/v1/examples/weather-current.json)

![Workout Summary on a 320 x 480 screen](gallery/320x480-workout-summary.png)

[`workout-summary`](../third_party/a2ui/catalogs/basic/v1/examples/workout-summary.json)

![Task Card on a 320 x 480 screen](gallery/320x480-task-card.png)

[`task-card`](../third_party/a2ui/catalogs/basic/v1/examples/task-card.json)

![Shipping Status on a 320 x 480 screen](gallery/320x480-shipping-status.png)

[`shipping-status`](../third_party/a2ui/catalogs/basic/v1/examples/shipping-status.json)

![Event Detail on a 320 x 480 screen](gallery/320x480-event-detail.png)

[`event-detail`](../third_party/a2ui/catalogs/basic/v1/examples/event-detail.json)

![Calendar Day on a 320 x 480 screen](gallery/320x480-calendar-day.png)

[`calendar-day`](../third_party/a2ui/catalogs/basic/v1/examples/calendar-day.json)

![Login Form with Validation on a 320 x 480 screen](gallery/320x480-login-form.png)

[`login-form`](../third_party/a2ui/catalogs/basic/v1/examples/login-form.json)

![Simple Login Form on a 320 x 480 screen](gallery/320x480-scaffold-simple-login-form.png)

[`scaffold-simple-login-form`](../third_party/a2ui/catalogs/basic/v1/examples/scaffold-simple-login-form.json)

## 480 x 480: 4" square displays

480 x 480 RGB panels on ESP32-S3 boards, here with the dark theme.

![Recipe Card on a 480 x 480 screen](gallery/480x480-recipe-card.png)

[`recipe-card`](../third_party/a2ui/catalogs/basic/v1/examples/recipe-card.json)

![Live Invitation Builder on a 480 x 480 screen](gallery/480x480-live-invitation-builder.png)

[`live-invitation-builder`](../third_party/a2ui/catalogs/basic/v1/examples/live-invitation-builder.json)

![Coffee Order on a 480 x 480 screen](gallery/480x480-coffee-order.png)

[`coffee-order`](../third_party/a2ui/catalogs/basic/v1/examples/coffee-order.json)

![Email Compose on a 480 x 480 screen](gallery/480x480-email-compose.png)

[`email-compose`](../third_party/a2ui/catalogs/basic/v1/examples/email-compose.json)

![Advanced Form Validator on a 480 x 480 screen](gallery/480x480-advanced-form-validator.png)

[`advanced-form-validator`](../third_party/a2ui/catalogs/basic/v1/examples/advanced-form-validator.json)

![Software Purchase on a 480 x 480 screen](gallery/480x480-software-purchase.png)

[`software-purchase`](../third_party/a2ui/catalogs/basic/v1/examples/software-purchase.json)

![Formatted Text on a 480 x 480 screen](gallery/480x480-scaffold-formatted-text.png)

[`scaffold-formatted-text`](../third_party/a2ui/catalogs/basic/v1/examples/scaffold-formatted-text.json)

![Interactive Button on a 480 x 480 screen](gallery/480x480-scaffold-interactive-button.png)

[`scaffold-interactive-button`](../third_party/a2ui/catalogs/basic/v1/examples/scaffold-interactive-button.json)

## 800 x 480: 4.3" to 7" RGB displays

800 x 480 panels on ESP32-S3 boards: one wide surface, or two side by side.

![Financial Data Grid on a 800 x 480 screen](gallery/800x480-financial-data-grid.png)

[`financial-data-grid`](../third_party/a2ui/catalogs/basic/v1/examples/financial-data-grid.json)

![Restaurant Card and Track List on a 800 x 480 screen](gallery/800x480-restaurant-card+track-list.png)

[`restaurant-card`](../third_party/a2ui/catalogs/basic/v1/examples/restaurant-card.json), [`track-list`](../third_party/a2ui/catalogs/basic/v1/examples/track-list.json)

![Complex Layout and Incremental Dashboard on a 800 x 480 screen](gallery/800x480-scaffold-complex-layout+incremental-dashboard.png)

[`scaffold-complex-layout`](../third_party/a2ui/catalogs/basic/v1/examples/scaffold-complex-layout.json), [`incremental-dashboard`](../third_party/a2ui/catalogs/basic/v1/examples/incremental-dashboard.json)

## 1024 x 600: 7" MIPI-DSI displays

1024 x 600, as on the ESP32-P4 board the library is tested on: three surfaces side by side.

![Music Player and Movie Card and Incremental on a 1024 x 600 screen](gallery/1024x600-music-player+movie-card+scaffold-incremental.png)

[`music-player`](../third_party/a2ui/catalogs/basic/v1/examples/music-player.json), [`movie-card`](../third_party/a2ui/catalogs/basic/v1/examples/movie-card.json), [`scaffold-incremental`](../third_party/a2ui/catalogs/basic/v1/examples/scaffold-incremental.json)

![Podcast Episode and Recipe Card and Product Card on a 1024 x 600 screen](gallery/1024x600-podcast-episode+recipe-card+product-card.png)

[`podcast-episode`](../third_party/a2ui/catalogs/basic/v1/examples/podcast-episode.json), [`recipe-card`](../third_party/a2ui/catalogs/basic/v1/examples/recipe-card.json), [`product-card`](../third_party/a2ui/catalogs/basic/v1/examples/product-card.json)
