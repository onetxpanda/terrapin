/*
 * This class runs the web server in a background thread.
 */

#include <iostream>

#include <QString>

#include "web.hpp"

#include "../httplib.h"

Web::Web(QObject* parent): QObject{parent} {}

Web::~Web() {}

void Web::serve() {
    httplib::Server svr;

    svr.Get("/", [](const httplib::Request &, httplib::Response &res) {
        res.set_content(R"sub(
<!doctype html>

<html lang="en">
<head>
<meta charset="utf-8">
<title></title>
<link rel="icon" href="data:;base64,iVBORw0KGgo=">
<link href="https://cdn.jsdelivr.net/npm/bootstrap@5.3.3/dist/css/bootstrap.min.css" rel="stylesheet" integrity="sha384-QWTKZyjpPEjISv5WaRU9OFeRpok6YctnYmDr5pNlyT2bRjXh0JMhjY6hW+ALEwIH" crossorigin="anonymous">
<script src="https://cdn.jsdelivr.net/npm/bootstrap@5.3.3/dist/js/bootstrap.bundle.min.js" integrity="sha384-YvpcrYf0tY3lHB60NNkmXc5s9fDVZLESaAA55NDzOxhy9GkcIdslK1eN7N6jIeHz" crossorigin="anonymous"></script>
<script src="https://cdn.jsdelivr.net/npm/jmuxer@2.0.7/dist/jmuxer.min.js"></script>

<style>
body {
    margin: 0px;
    background-color: black;
    text-align: center;
}

.video-container {
    background-color: #1e293b;
    height: 100vh;
}

.video-container #video {
    height: fit-content;
    width: fit-content;
    position: relative;
    margin: 0 auto;
}

.video-container #video video {
    height: 100vh;
    max-width: 100vw;
}

</style>
</head>
<body>
    <div class="video-container">
        <div id="video">
          <video id="visual_video" autoplay muted></video>
        </div>
    </div>
<body>
    <script>
    function setup_visual_video() {
        const videoElement = document.getElementById("visual_video");
        videoElement.latencyHint = 0.075;

        window.visual_jmuxer = new JMuxer({
            node: 'visual_video',
            mode: 'video',
            flushingTime: 0,
            fps: 30,
            debug: false
        });

        var visual_video_ws = new WebSocket(`ws://${window.location.hostname}:8081/`);
        visual_video_ws.binaryType = 'arraybuffer';
        visual_video_ws.onopen = (event) => {
            
        };
        visual_video_ws.onclose = (event) => {
            setTimeout(function(){
                visual_video_ws = new WebSocket(`ws://${window.location.hostname}:8081/`);
            }, 1000);
        };
        visual_video_ws.onmessage = (event) => {
            if (!document.hidden) {
                window.visual_jmuxer.feed({
                    video: new Uint8Array(event.data)
                });
            }
        };
    }

    window.onload = function() {
        setup_visual_video();
    }
    </script>
</body>
</html>
        )sub", "text/html");
    });

    svr.listen("0.0.0.0", 8080);
}

