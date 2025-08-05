FROM ubuntu:22.04

RUN apt-get update && \
    apt-get install -y \
    g++ \
    cmake \
    pkg-config \
    libgstreamer1.0-dev \
    libgstreamer-plugins-base1.0-dev \
    libx264-dev \
    gstreamer1.0-plugins-base \
    gstreamer1.0-plugins-good \
    gstreamer1.0-plugins-bad \
    gstreamer1.0-plugins-ugly \
    gstreamer1.0-libav \
    gstreamer1.0-tools

WORKDIR /app
COPY . .

RUN gst-launch-1.0 -v \
      videotestsrc ! videoconvert ! x264enc tune=zerolatency ! rtph264pay config-interval=1 pt=96 ! \
      udpsink host=<janus-ip> port=8004


RUN g++ -o app main.cpp `pkg-config --cflags --libs gstreamer-1.0 gstreamer-video-1.0`

CMD ["./app"]
