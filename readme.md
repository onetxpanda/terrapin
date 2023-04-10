### Terrapin

This is a baby tortoise safety monitoring system for Raspberry Pi 4, designed specifically for the [Seeedstudio reTerminal](https://www.seeedstudio.com/ReTerminal-with-CM4-p-4904.html). It will likely work as-is on the larger [Seeedstudio reTerminal](https://www.seeedstudio.com/reTerminal-DM-p-5616.html) but I have not tested that, it may require minor changes.

Terrapin captures video from a locally attached camera sensor, displays it on the reTerminal screen, and overlays the video with habitat information such as temperature, humidity, the status of light and heat lamps, and safety warnings. The overlay is implemented with QtQuick, allowing for realtime animations and graphics, 

It also supports streaming the UI in realtime to another computer, or Youtube Live, while excluding parts of the UI that should only be shown on the local screen (settings, debug information, statistics).

For those who are technically inclined or interested in reusing the code for another purpose, the UI is a QtQuick scene and there is a post-rendering step to handle the video encoding. Rendered frames are being passed from the GPU to the Raspberry Pi h264 hardware encoder using DMABufs (zerocopy). Anything you can do with Qt/QML (or draw with OpenGL) can be encoded and streamed in realtime without hi gh CPU use.

### Features (updated 2023-4-08)

* Realtime h264 streaming of habitat with overlay
* Ability to exclude QML/OpenGL elements from being "burned-in" to the encoded video stream while still displaying them on-screen
    * The desired layer of the QML scene is being encoded in realtime, not the entire screen
* Wireless sensor and heat lamp / UV light status options:
    * Direct Bluetooth LE connection to SwitchBot devices
        * Uses officially supported and documented Switchbot Bluetooth LE API
        * More reliable than alternatives as it does not depend on Wi-Fi, cloud services or external hub
        * Allows habitat to be portable without losing monitoring capabilities
    * HomeAssistant integration
        * Does not depend on a particular manufacturer
        * Requires a HomeAssistant installation
        * Vulnerable to Wi-Fi disruptions
* LED/Buzzer/SMS notifications for safety issues
    * Heat lamp failure
        * Monitors realtime energy usage of the heat lamp to detect failure
    * Habitat temperature/humidity out of safe range
    * All three notification types can be disabled in the settings panel
    * SMS is supported via Twilio API

### Planned

* Realtime multi-area surface temperature monitoring of substrate
    * Tired of getting out the laser thermometer all the time? Me too
    * LED/Buzzer/SMA notification if cold/hot areas are out of range
* Move to Qt6
* Use RHI/Vulkan for rendering
* Use Vulkan compute shaders for machine vision
* ML detection and notification if tortoise flips over back
* Live camera controls
    * Framerate
    * Resolution
    * Image attributes (brightness/contrast/denoise)

### Technical details

High performance and flexibility are both a requirement, so there are some complex parts of the code that enable it to work the way it does without high CPU use. It isn't a simple screen capturing system or CPU-drawn text overlay.

#### Camera 

Video frames from a CSI camera sensor are received using libcamera, which supplies the frame as a dmabuf file descriptor, enabling zero-copy rendering. 

The dmabufs are imported into OpenGL using EGLImage, and then a GL texture is created from the EGLImage.

Once the frame is available as a GL texture, it is rendered in a custom QtQuick element using GL shaders (which transparently convert from YUV420 image format to RGBA, thanks to the GL_TEXTURE_EXTERNAL_OES extension).

In other words, it's not an underlay or a separate DRM plane, it's part of the QML scene itself. This is important as it enables the video streaming system to work the way it needs to without streaming/recording everything on-screen (specific overlays can be shown locally but not "burned-in" on the stream).

Once the QML scene is rendered by the GPU, the parts of the scene that we want to be included in the video stream are exported as a dmabuf, and sent over to the hardware h264 video encoder for recording/streaming. This allows for both flexibility and realtime performance without high CPU usage.

Because we're using QtQuick and GPU rendering, we csn do far more than simple text or line drawing overlays on the video.

Anything that can be done in Qt/QML or OpenGL will work, including full framerate 3D rendered overlays, transparent graphic overlays, animations/transitions, picture-in-picture video from a 2nd camera, realtime GL shader effects, etc. And all of those things can be selectively included in the video stream, or only shown locally on-screen.

Instead, a specific *layer* of the rendered QtQuick scene, with just the desired overlay elements that should appear in the video stream, are captured in realtime. To do this it is using a custom dmabuf rendering step to move the rendered frames from OpenGL to the hardware h264 video encoder.

This prevents undesired parts of the UI from being "burned-in" the video stream just
because they are on-screen, and also allows it to continue recording/streaming independent of what is being shown on the local screen, even if the entire screen is covered by the video playback screen or the settings panel.

