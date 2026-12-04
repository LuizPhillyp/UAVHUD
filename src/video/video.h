#pragma once

#include <gst/gst.h>
#include <gst/app/gstappsink.h>
#include <QString>
#include <memory>
#include <string>
#include <vector>

enum class ReceiverStatus{

    Inactive,
    Stopped,
    Starting,
    Receiving,
    Error

};

struct VideoDevice{

    std::string name;
    std::shared_ptr<GstDevice> native;

};

class VideoReceiver{

    private:
        GstElement* pipeline = nullptr;
        GstAppSink* sink = nullptr;
        GstBus* bus = nullptr;

        ReceiverStatus status = ReceiverStatus::Inactive;
        bool hasEstablishedConnection = false;
        void log(const QString& text);

        void reportBusMessage(GstMessage* message, bool warning);
        static constexpr const char* processingPipeline = "decodebin name=decoder ! "
                                                          "videoconvert ! "
                                                          "video/x-raw,format=RGBA ! "
                                                          "appsink name=sink max-buffers=3 drop=true "
                                                          "sync=false wait-on-eos=false";

        bool activatePipeline();

    public:
        VideoReceiver() = default;
        VideoReceiver(const VideoReceiver&) = delete;
        VideoReceiver& operator=(const VideoReceiver&) = delete;

        ~VideoReceiver();

        void stop();

        bool start(const VideoDevice& device, GstCaps* requestedCaps = nullptr);

        bool startRTSP(const std::string& url);

        void deactivate();

        GstCaps* getStreamInfo() const;

        GstCaps* getDecodedStreamInfo() const;

        GstCaps* getSupportedCapabilities(const VideoDevice& device);

        std::vector<VideoDevice> discoverDevices();

        void processBusMessages();

        ReceiverStatus getStatus();

        GstSample* pullFrame();

};
