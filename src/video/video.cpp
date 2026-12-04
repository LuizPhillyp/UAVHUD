#include "video.h"

#include <iostream>
#include <utility>

void VideoReceiver::log(const QString& text){

    auto& output = text.startsWith("Error:") || text.startsWith("Warning ") ? std::cerr : std::cout;
    output << "VIDEO: " << text.toStdString() << std::endl;

}

void VideoReceiver::reportBusMessage(GstMessage* message, bool warning){

    GError* error = nullptr;
    gchar* debug = nullptr;
    if (warning){

        gst_message_parse_warning(message, &error, &debug);

    } else{

        gst_message_parse_error(message, &error, &debug);

    }
    gchar* path = GST_MESSAGE_SRC(message) ? gst_object_get_path_string(GST_MESSAGE_SRC(message)) : nullptr;
    QString text = QString(warning ? "Warning: " : "Error: ") +
                   QString::fromUtf8(error ? error->message : "Unknown error") +
                   " | element=" + QString::fromUtf8(path ? path : "unknown");
    if (error){

        text += " | code=" + QString::number(error->code);

    }

    if (debug && *debug){

        text += " | debug=" + QString::fromUtf8(debug);

    }
    log(text);
    g_free(path);
    g_free(debug);
    if (error){

        g_error_free(error);

    }

}

bool VideoReceiver::activatePipeline(){

    bus = gst_element_get_bus(pipeline);
    log("Starting video pipeline");

    if (gst_element_set_state(pipeline, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE){

        log("Error: failed to start video pipeline");

        GstMessage* failure = bus ? gst_bus_pop_filtered(bus, GST_MESSAGE_ERROR) : nullptr;
        if (failure){

            reportBusMessage(failure, false);
            gst_message_unref(failure);

        }
        stop();
        status = ReceiverStatus::Error;
        return false;

    }

    status = ReceiverStatus::Starting;
    return true;

}

VideoReceiver::~VideoReceiver(){

    stop();

}

void VideoReceiver::stop(){

    if (pipeline){

        gst_element_set_state(pipeline, GST_STATE_NULL);

    }

    if (bus){

        gst_object_unref(bus);

    }

    if (sink){

        gst_object_unref(sink);

    }

    if (pipeline){

        gst_object_unref(pipeline);

    }

    pipeline = nullptr;
    sink = nullptr;
    bus = nullptr;

    status = hasEstablishedConnection ? ReceiverStatus::Stopped : ReceiverStatus::Inactive;

}

bool VideoReceiver::start(const VideoDevice& device, GstCaps* requestedCaps){

    stop();
    log(QString("Opening device: ") + QString::fromStdString(device.name));

    if (!device.native){

        log("Error: video device unavailable");
        status = ReceiverStatus::Error;
        return false;

    }

    hasEstablishedConnection = false;

    GstElement* source = gst_device_create_element(device.native.get(), nullptr);

    if (!source){

        log(QString("Error: cannot create video source: ") + QString::fromStdString(device.name));

        status = ReceiverStatus::Error;
        return false;

    }

    GError* error = nullptr;

    pipeline = gst_parse_launch(processingPipeline, &error);

    if (error || !pipeline){

        log(QString("Error: cannot create video pipeline: ") +
            QString::fromUtf8(error ? error->message : "Unknown error"));

        if (error){

            g_error_free(error);

        }

        gst_object_unref(source);

        stop();
        status = ReceiverStatus::Error;
        return false;

    }

    if (!gst_bin_add(GST_BIN(pipeline), source)){

        log("Error: failed to add video source");

        gst_object_unref(source);

        stop();
        status = ReceiverStatus::Error;
        return false;

    }

    GstElement* decoder = gst_bin_get_by_name(GST_BIN(pipeline), "decoder");

    GstElement* sinkElement = gst_bin_get_by_name(GST_BIN(pipeline), "sink");

    if (sinkElement){

        sink = GST_APP_SINK(sinkElement);

    }

    GstCaps* allowedCaps = getSupportedCapabilities(device);

    if (requestedCaps){

        GstCaps* intersection = gst_caps_intersect(allowedCaps, requestedCaps);

        gst_caps_unref(allowedCaps);

        allowedCaps = intersection;

    }

    bool linked =
        decoder && sink && !gst_caps_is_empty(allowedCaps) && gst_element_link_filtered(source, decoder, allowedCaps);

    gst_caps_unref(allowedCaps);

    if (decoder){

        gst_object_unref(decoder);

    }

    if (!linked){

        log("Error: failed to link video source or unsupported caps");

        stop();
        status = ReceiverStatus::Error;
        return false;

    }

    return activatePipeline();

}

bool VideoReceiver::startRTSP(const std::string& url){

    stop();
    hasEstablishedConnection = false;
    log("Opening RTSP video source");

    GError* error = nullptr;

    std::string description =
        "rtspsrc name=source ! application/x-rtp,media=video ! " + std::string(processingPipeline);

    pipeline = gst_parse_launch(description.c_str(), &error);

    if (error || !pipeline){

        log(QString("Error: cannot create RTSP pipeline: ") +
            QString::fromUtf8(error ? error->message : "Unknown error"));
        if (error){

            g_error_free(error);

        }
        stop();
        status = ReceiverStatus::Error;
        return false;

    }

    GstElement* source = gst_bin_get_by_name(GST_BIN(pipeline), "source");
    GstElement* sinkElement = gst_bin_get_by_name(GST_BIN(pipeline), "sink");

    if (sinkElement){

        sink = GST_APP_SINK(sinkElement);

    }

    if (!source || !sink){

        log("Error: RTSP source or appsink missing");
        if (source){

            gst_object_unref(source);

        }
        stop();
        status = ReceiverStatus::Error;
        return false;

    }

    g_object_set(source, "location", url.c_str(), nullptr);

    g_signal_connect(source, "select-stream",
                     G_CALLBACK(+[](GstElement* element, guint number, GstCaps* caps, gpointer) -> gboolean{

                         if (!caps || gst_caps_is_empty(caps) || gst_caps_is_any(caps)){

                             return FALSE;

                         }

                         const GstStructure* structure = gst_caps_get_structure(caps, 0);
                         if (g_strcmp0(gst_structure_get_string(structure, "media"), "video") != 0){

                             return FALSE;

                         }

                         gpointer selected = g_object_get_data(G_OBJECT(element), "uavhud-video-track");
                         if (selected){

                             return GPOINTER_TO_UINT(selected) == number + 1;

                         }

                         g_object_set_data(G_OBJECT(element), "uavhud-video-track", GUINT_TO_POINTER(number + 1));
                         return TRUE;

                     }),
                     nullptr);

    gst_object_unref(source);

    return activatePipeline();

}

void VideoReceiver::deactivate(){

    hasEstablishedConnection = false;

    stop();
    log("Video disconnected");

}

GstCaps* VideoReceiver::getStreamInfo() const{

    if (!pipeline){

        return nullptr;

    }

    GstElement* decoder = gst_bin_get_by_name(GST_BIN(pipeline), "decoder");

    if (!decoder){

        return nullptr;

    }

    GstPad* pad = gst_element_get_static_pad(decoder, "sink");

    gst_object_unref(decoder);

    if (!pad){

        return nullptr;

    }

    GstCaps* caps = gst_pad_get_current_caps(pad);

    gst_object_unref(pad);

    return caps;

}

GstCaps* VideoReceiver::getDecodedStreamInfo() const{

    if (!sink){

        return nullptr;

    }

    GstPad* pad = gst_element_get_static_pad(GST_ELEMENT(sink), "sink");
    if (!pad){

        return nullptr;

    }

    GstCaps* caps = gst_pad_get_current_caps(pad);
    gst_object_unref(pad);
    return caps;

}

GstCaps* VideoReceiver::getSupportedCapabilities(const VideoDevice& device){

    GstCaps* supportedCaps = gst_caps_new_empty();

    if (!device.native){

        return supportedCaps;

    }

    GstCaps* deviceCaps = gst_device_get_caps(device.native.get());

    if (!deviceCaps){

        return supportedCaps;

    }

    for (guint i = 0; i < gst_caps_get_size(deviceCaps); i++){

        const GstCapsFeatures* features = gst_caps_get_features(deviceCaps, i);

        if (!gst_caps_features_is_any(features) &&
            gst_caps_features_is_equal(features, GST_CAPS_FEATURES_MEMORY_SYSTEM_MEMORY)){

            gst_caps_append_structure(supportedCaps, gst_structure_copy(gst_caps_get_structure(deviceCaps, i)));

        }

    }

    gst_caps_unref(deviceCaps);

    return supportedCaps;

}

std::vector<VideoDevice> VideoReceiver::discoverDevices(){

    std::vector<VideoDevice> devices;

    GstDeviceMonitor* monitor = gst_device_monitor_new();

    if (!monitor){

        return devices;

    }

    gst_device_monitor_set_show_all_devices(monitor, TRUE);

    GList* list = nullptr;

    if (gst_device_monitor_add_filter(monitor, "Video/Source", nullptr)){

        list = gst_device_monitor_get_devices(monitor);

    }

    for (GList* item = list; item; item = item->next){

        GstDevice* device = GST_DEVICE(item->data);

        gchar* name = gst_device_get_display_name(device);

        std::string label = name ? name : "Video source";

        g_free(name);

        GstElement* source = gst_device_create_element(device, nullptr);

        if (!source){

            std::cerr << "FAILED TO CREATE VIDEO SOURCE: " << label << '\n';

            continue;

        }

        GstElementFactory* factory = gst_element_get_factory(source);

        const gchar* interface = factory ? GST_OBJECT_NAME(factory) : G_OBJECT_TYPE_NAME(source);

        label += std::string(" [") + interface + "]";

        gst_object_unref(source);

        gst_object_ref(device);

        devices.push_back({label, std::shared_ptr<GstDevice>(device, gst_object_unref)});

    }

    g_list_free_full(list, gst_object_unref);
    gst_object_unref(monitor);

    return devices;

}

void VideoReceiver::processBusMessages(){

    if (!bus){

        return;

    }

    while (GstMessage* message = gst_bus_pop(bus)){

        bool failed = false;

        switch (GST_MESSAGE_TYPE(message)){

        case GST_MESSAGE_ERROR:{

            reportBusMessage(message, false);

            failed = true;
            break;

        }

        case GST_MESSAGE_EOS:{

            log("End of video stream");

            failed = true;
            break;

        }

        case GST_MESSAGE_PROGRESS:{

            GstProgressType type;
            gchar* code = nullptr;
            gchar* text = nullptr;
            gst_message_parse_progress(message, &type, &code, &text);
            if (text && *text){

                log(QString::fromUtf8(text));

            }
            g_free(code);
            g_free(text);
            break;

        }
        case GST_MESSAGE_STATE_CHANGED:{

            GstState oldState, newState, pending;
            gst_message_parse_state_changed(message, &oldState, &newState, &pending);
            if (GST_MESSAGE_SRC(message) == GST_OBJECT(pipeline) && status == ReceiverStatus::Starting){

                log(QString("Pipeline: ") + gst_element_state_get_name(newState));

            }
            break;

        }
        case GST_MESSAGE_WARNING:{

            reportBusMessage(message, true);
            break;

        }
        default:
            break;

        }

        gst_message_unref(message);

        if (failed){

            stop();
            status = ReceiverStatus::Error;
            return;

        }

    }

}

ReceiverStatus VideoReceiver::getStatus(){

    processBusMessages();

    return status;

}

GstSample* VideoReceiver::pullFrame(){

    processBusMessages();
    if (!sink){

        return nullptr;

    }
    GstSample* sample = gst_app_sink_try_pull_sample(sink, 0);
    if (sample){

        status = ReceiverStatus::Receiving;
        hasEstablishedConnection = true;

    }

    return sample;

}
