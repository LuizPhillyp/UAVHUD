#include "configuration/configuration.h"
#include "hud/hud.h"
#include "rendering/rendering.h"
#include "telemetry/telemetry.h"
#include "video/video.h"

#include <QGuiApplication>
#include <QOpenGLFramebufferObject>
#include <QQuickOpenGLUtils>
#include <QSGRendererInterface>
#include <QSurfaceFormat>
#include <QThread>
#include <QTimer>
#include <qqml.h>
#include <iostream>
#include <memory>
#include <stdexcept>

static void initializeLibraries();

static void initializeOpenGL(QOpenGLContext& context);

static void loadScene(Renderer& renderer, Window& window, Configuration& configuration,
                      Telemetry& telemetry, HUDManager& hudManager);

static void startTelemetry(QThread& thread, std::unique_ptr<TelemetryReceiver>& owner);

static void setWindowCallbacks(Window& window, QOpenGLContext& context, Renderer& renderer,
                          Composer& composer, VideoReceiver& videoReceiver, VideoTexture& videoTexture,
                          TelemetryReceiver& telemetryReceiver, Telemetry& telemetry,
                          Configuration& configuration, AnimationClock& animationClock, bool& videoReady);

static void startStatusTimer(QTimer& timer, Configuration& configuration, TelemetryReceiver& receiver);

static void restoreConnections(Configuration& configuration);

static void clearWindowCallbacks(Window& window);

static void stopTelemetry(QThread& thread, TelemetryReceiver& receiver);

static void updateVideo(VideoReceiver& receiver, VideoTexture& texture, Configuration& configuration, bool& videoReady);

static void updateTelemetry(TelemetryReceiver& receiver, Configuration& configuration, Telemetry& telemetry);

static bool renderScene(Renderer& renderer, Window& window);

static void composeFrame(QOpenGLContext& context, Window& window, Composer& composer,
                         Renderer& renderer, const VideoTexture& texture, bool videoReady);

int main(int argc, char* argv[]){

    QGuiApplication application(argc, argv);
    initializeLibraries();

    VideoReceiver videoReceiver;
    QThread telemetryThread;
    
    auto telemetryOwner = std::make_unique<TelemetryReceiver>();
    auto& telemetryReceiver = *telemetryOwner;

    Configuration configuration(videoReceiver, telemetryReceiver);
    Telemetry telemetry;
    HUDManager hudManager;

    AnimationClock animationClock;
    animationClock.install();

    QOpenGLContext context;
    initializeOpenGL(context);

    Window window(600, 400, "UAV_HUD");
    window.setFormat(context.format());

    VideoTexture videoTexture;
    Renderer renderer(context);
    Composer composer;
    loadScene(renderer, window, configuration, telemetry, hudManager);

    bool videoReady = false;
    QTimer statusTimer;

    startTelemetry(telemetryThread, telemetryOwner);

    setWindowCallbacks(window, context, renderer, composer, videoReceiver, videoTexture,
                  telemetryReceiver, telemetry, configuration, animationClock, videoReady);

    startStatusTimer(statusTimer, configuration, telemetryReceiver);

    window.show();

    restoreConnections(configuration);

    const int result = application.exec();

    statusTimer.stop();
    clearWindowCallbacks(window);
    configuration.saveConnectionState();
    stopTelemetry(telemetryThread, telemetryReceiver);

    return result;
}

static void initializeLibraries(){

    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    gst_init(nullptr, nullptr);
    qmlRegisterType<Instrument>("UAVHUD", 1, 0, "Instrument");

}

static void initializeOpenGL(QOpenGLContext& context){

    QSurfaceFormat format;
    format.setVersion(3, 3);
    format.setProfile(QSurfaceFormat::CoreProfile);
    context.setFormat(format);

    if (!context.create()){

        throw std::runtime_error("Failed to create OpenGL context");

    }

}

static void loadScene(Renderer& renderer, Window& window, Configuration& configuration,
                      Telemetry& telemetry, HUDManager& hudManager){

    renderer.setContextProperty("configuration", &configuration);
    renderer.setContextProperty("telemetry", &telemetry);
    renderer.setContextProperty("hudManager", &hudManager);
    renderer.setContextProperty("applicationWindow", &window);

    configuration.refreshVideoDevices();
    configuration.restoreLocalVideoSelection();

    if (!renderer.load("qml/Main.qml")){

        throw std::runtime_error("Failed to load QML scene");

    }

    auto* container = renderer.getRoot()->findChild<QQuickItem*>("hudContainer");
    if (!container){

        throw std::runtime_error("Missing HUD container");

    }

    hudManager.initialize(renderer.getEngine(), container);

}

static void startTelemetry(QThread& thread, std::unique_ptr<TelemetryReceiver>& owner){

    auto* receiver = owner.get();
    receiver->moveToThread(&thread);
    QObject::connect(&thread, &QThread::finished, receiver, &QObject::deleteLater);
    owner.release();
    thread.start();

}

static void setWindowCallbacks(Window& window, QOpenGLContext& context, Renderer& renderer,
                          Composer& composer, VideoReceiver& videoReceiver, VideoTexture& videoTexture,
                          TelemetryReceiver& telemetryReceiver, Telemetry& telemetry,
                          Configuration& configuration, AnimationClock& animationClock, bool& videoReady){

    window.onInput = [&renderer](QEvent* event){

        renderer.handleInput(event);

    };

    window.onUpdate = [&]{

        if (!context.makeCurrent(&window)){

            std::cerr << "Failed to activate OpenGL context\n";
            window.requestUpdate();
            return;

        }

        updateVideo(videoReceiver, videoTexture, configuration, videoReady);
        updateTelemetry(telemetryReceiver, configuration, telemetry);
        animationClock.advance();

        if (!renderScene(renderer, window)){

            QGuiApplication::exit(1);
            return;

        }

        composeFrame(context, window, composer, renderer, videoTexture, videoReady);
        window.requestUpdate();

    };

}

static void startStatusTimer(QTimer& timer, Configuration& configuration, TelemetryReceiver& receiver){

    QObject::connect(&timer, &QTimer::timeout, &configuration, [&configuration, &receiver]{

        configuration.updateTelemetry(receiver.getData());

    });
    timer.start(1000);

}

static void restoreConnections(Configuration& configuration){

    QTimer::singleShot(0, &configuration, &Configuration::connectSavedSources);

}

static void clearWindowCallbacks(Window& window){

    window.onUpdate = {};
    window.onInput = {};

}

static void stopTelemetry(QThread& thread, TelemetryReceiver& receiver){

    QMetaObject::invokeMethod(&receiver, [&receiver]{

        receiver.stop();

    }, Qt::BlockingQueuedConnection);

    thread.quit();
    thread.wait();

}

static void updateVideo(VideoReceiver& receiver, VideoTexture& texture, Configuration& configuration, bool& videoReady){

    if (GstSample* sample = receiver.pullFrame()){

        videoReady = texture.update(sample);
        gst_sample_unref(sample);

    }

    if (configuration.update() != ReceiverStatus::Receiving){

        videoReady = false;

    }

}

static void updateTelemetry(TelemetryReceiver& receiver, Configuration& configuration, Telemetry& telemetry){

    const TelemetryData snapshot = receiver.getData();
    configuration.updateTelemetry(snapshot);
    telemetry.update(snapshot);

}

static bool renderScene(Renderer& renderer, Window& window){

    if (!renderer.render(window.width(), window.height(), window.devicePixelRatio())){

        std::cerr << "Failed to render QML scene\n";
        return false;

    }

    return true;

}

static void composeFrame(QOpenGLContext& context, Window& window, Composer& composer,
                         Renderer& renderer, const VideoTexture& texture, bool videoReady){

    if (!context.makeCurrent(&window)){

        std::cerr << "Failed to restore OpenGL context\n";
        return;

    }

    QQuickOpenGLUtils::resetOpenGLState();
    QOpenGLFramebufferObject::bindDefault();

    const int width = qRound(window.width() * window.devicePixelRatio());
    const int height = qRound(window.height() * window.devicePixelRatio());

    if (!composer.composeTextures(videoReady ? texture.getTexture() : TextureView{}, renderer.getTexture(), width,
                                  height)){

        return;

    }

    context.swapBuffers(&window);

}
