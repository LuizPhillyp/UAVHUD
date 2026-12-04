#include "rendering.h"

#include <gst/video/video.h>
#include <QCoreApplication>
#include <QEvent>
#include <QFileInfo>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQuickGraphicsDevice>
#include <QQuickRenderTarget>
#include <QVector2D>
#include <algorithm>
#include <iostream>

void AnimationClock::advance(){

    const qint64 now = wall.elapsed();
    time += now - previous;
    advanceAnimation();
    previous = now;

}

bool VideoTexture::update(GstSample* sample){

    if (!sample){

        return false;

    }

    if (!isInitialized() && !initializeOpenGLFunctions()){

        std::cerr << "FAILED TO INITIALIZE OPENGL FUNCTIONS\n";
        return false;

    }

    GstVideoInfo info;

    GstCaps* caps = gst_sample_get_caps(sample);
    GstBuffer* buffer = gst_sample_get_buffer(sample);

    if (!caps || !buffer){

        return false;

    }

    if (!gst_video_info_from_caps(&info, caps)){

        return false;

    }

    if (GST_VIDEO_INFO_FORMAT(&info) != GST_VIDEO_FORMAT_RGBA){

        return false;

    }

    GstVideoFrame frame{};

    if (!gst_video_frame_map(&frame, &info, buffer, GST_MAP_READ)){

        return false;

    }

    int frameWidth = GST_VIDEO_FRAME_WIDTH(&frame);
    int frameHeight = GST_VIDEO_FRAME_HEIGHT(&frame);
    int stride = GST_VIDEO_FRAME_PLANE_STRIDE(&frame, 0);

    void* pixels = GST_VIDEO_FRAME_PLANE_DATA(&frame, 0);

    if (!pixels || frameWidth <= 0 || frameHeight <= 0 || stride < frameWidth * 4 || stride % 4 != 0){

        gst_video_frame_unmap(&frame);

        std::cerr << "UNSUPPORTED VIDEO FRAME LAYOUT\n";
        return false;

    }

    if (texture == 0){

        glGenTextures(1, &texture);

        glBindTexture(GL_TEXTURE_2D, texture);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    } else{

        glBindTexture(GL_TEXTURE_2D, texture);

    }

    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, stride / 4);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);

    if (width != frameWidth || height != frameHeight){

        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, frameWidth, frameHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);

        width = frameWidth;
        height = frameHeight;

    }

    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, frameWidth, frameHeight, GL_RGBA, GL_UNSIGNED_BYTE, pixels);

    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

    glBindTexture(GL_TEXTURE_2D, 0);

    gst_video_frame_unmap(&frame);

    return true;

}

TextureView VideoTexture::getTexture() const{

    return {texture, width, height};

}

Window::Window(int width, int height, const char* title){

    resize(width, height);
    setTitle(title);
    setSurfaceType(QSurface::OpenGLSurface);

}

void Window::exposeEvent(QExposeEvent*){

    if (isExposed() && onUpdate){

        onUpdate();

    }

}

bool Window::event(QEvent* event){

    switch (event->type()){

    case QEvent::UpdateRequest:{

        if (isExposed() && onUpdate){

            onUpdate();

        }

        return true;

    }

    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonRelease:
    case QEvent::MouseButtonDblClick:
    case QEvent::MouseMove:
    case QEvent::Wheel:
    case QEvent::KeyPress:
    case QEvent::KeyRelease:{

        if (onInput){

            onInput(event);
            return true;

        }

        break;

    }

    default:
        break;

    }

    return QWindow::event(event);

}

bool Renderer::initialize(){

    if (!initializeOpenGLFunctions()){

        std::cerr << "FAILED TO INITIALIZE OPENGL FUNCTIONS\n";
        return false;

    }

    if (!renderControl.initialize()){

        std::cerr << "FAILED TO INITIALIZE QT QUICK RENDERER\n";
        return false;

    }

    initialized = true;

    return true;

}

void Renderer::resizeTarget(int targetWidth, int targetHeight, qreal devicePixelRatio){

    GLuint previousTexture = texture;

    glGenTextures(1, &texture);

    glBindTexture(GL_TEXTURE_2D, texture);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, targetWidth, targetHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);

    glBindTexture(GL_TEXTURE_2D, 0);

    QQuickRenderTarget target = QQuickRenderTarget::fromOpenGLTexture(texture, QSize(targetWidth, targetHeight));

    target.setDevicePixelRatio(devicePixelRatio);

    quickWindow.setRenderTarget(target);

    if (previousTexture != 0){

        glDeleteTextures(1, &previousTexture);

    }

    width = targetWidth;
    height = targetHeight;

}

Renderer::Renderer(QOpenGLContext& context) : quickWindow(&renderControl){

    quickWindow.setFormat(context.format());

    quickWindow.setColor(Qt::transparent);

    quickWindow.setGraphicsDevice(QQuickGraphicsDevice::fromOpenGLContext(&context));

}

bool Renderer::load(const QString& file){

    if (rootItem){

        return false;

    }

    QQmlComponent component(&engine, QUrl::fromLocalFile(QFileInfo(file).absoluteFilePath()));

    if (component.isError()){

        std::cerr << component.errorString().toStdString();
        return false;

    }

    QObject* object = component.create();

    if (!object){

        std::cerr << component.errorString().toStdString();
        return false;

    }

    rootItem = qobject_cast<QQuickItem*>(object);

    if (!rootItem){

        delete object;

        std::cerr << "QML ROOT IS NOT A QQUICKITEM\n";
        return false;

    }

    rootItem->setParent(quickWindow.contentItem());
    rootItem->setParentItem(quickWindow.contentItem());

    rootItem->forceActiveFocus();

    return true;

}

void Renderer::handleInput(QEvent* event){

    if (!rootItem || !event){

        return;

    }

    QCoreApplication::sendEvent(&quickWindow, event);

}

bool Renderer::render(int logicalWidth, int logicalHeight, qreal devicePixelRatio){

    if (!rootItem || logicalWidth <= 0 || logicalHeight <= 0){

        return false;

    }

    int targetWidth = qRound(logicalWidth * devicePixelRatio);
    int targetHeight = qRound(logicalHeight * devicePixelRatio);

    if (targetWidth <= 0 || targetHeight <= 0){

        return false;

    }

    quickWindow.resize(logicalWidth, logicalHeight);

    quickWindow.contentItem()->setSize(QSizeF(logicalWidth, logicalHeight));

    if (!initialized && !initialize()){

        return false;

    }

    if (texture == 0 || width != targetWidth || height != targetHeight ||
        quickWindow.renderTarget().devicePixelRatio() != devicePixelRatio){

        resizeTarget(targetWidth, targetHeight, devicePixelRatio);

    }

    renderControl.polishItems();
    renderControl.beginFrame();
    renderControl.sync();
    renderControl.render();
    renderControl.endFrame();

    return true;

}

TextureView Renderer::getTexture() const{

    return {texture, width, height};

}

void Renderer::setContextProperty(const QString& name, QObject* object){

    engine.rootContext()->setContextProperty(name, object);

}

bool Composer::initialize(){

    if (!initializeOpenGLFunctions()){

        std::cerr << "FAILED TO INITIALIZE OPENGL FUNCTIONS\n";
        return false;

    }

    const char* vertexShader = R"(
        #version 330 core

        out vec2 uv;

        void main(){

            vec2 position = vec2(
                (gl_VertexID << 1) & 2,
                gl_VertexID & 2
            );

            uv = vec2(position.x, 1.0 - position.y);

            gl_Position = vec4(position * 2.0 - 1.0, 0.0, 1.0);

        }
    )";

    const char* fragmentShader = R"(
        #version 330 core

        in vec2 uv;

        uniform sampler2D videoTexture;
        uniform sampler2D hudTexture;

        uniform vec2 videoScale;

        uniform bool hasVideo;
        uniform bool hasHUD;

        out vec4 color;

        void main(){

            vec2 videoUV = (uv - 0.5) * videoScale + 0.5;
            vec2 hudUV = vec2(uv.x, 1.0 - uv.y);

            vec3 video = vec3(0.0);
            vec4 hud = vec4(0.0);

            if (hasVideo){

                video = texture(videoTexture, videoUV).rgb;

            }

            if (hasHUD){

                hud = texture(hudTexture, hudUV);

            }

            color = vec4(
                hud.rgb + video * (1.0 - hud.a),
                1.0
            );

        }
    )";

    if (!program.addShaderFromSourceCode(QOpenGLShader::Vertex, vertexShader) ||
        !program.addShaderFromSourceCode(QOpenGLShader::Fragment, fragmentShader) || !program.link()){

        std::cerr << "SHADER ERROR: " << program.log().toStdString() << '\n';

        program.removeAllShaders();

        return false;

    }

    glGenVertexArrays(1, &vertexArray);

    initialized = true;

    return true;

}

bool Composer::composeTextures(const TextureView& video, const TextureView& hud, int targetWidth, int targetHeight){

    if (!initialized && !initialize()){

        return false;

    }

    if (targetWidth <= 0 || targetHeight <= 0){

        return false;

    }

    glViewport(0, 0, targetWidth, targetHeight);

    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_SCISSOR_TEST);

    bool hasVideo = video.id != 0 && video.width > 0 && video.height > 0;

    bool hasHUD = hud.id != 0 && hud.width > 0 && hud.height > 0;

    QVector2D videoScale(1.0f, 1.0f);

    if (hasVideo){

        double scale =
            std::max(static_cast<double>(targetWidth) / video.width, static_cast<double>(targetHeight) / video.height);

        videoScale = QVector2D(targetWidth / (video.width * scale), targetHeight / (video.height * scale));

    }

    if (!program.bind()){

        return false;

    }

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, hasVideo ? video.id : 0);

    program.setUniformValue("videoTexture", 0);

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, hasHUD ? hud.id : 0);

    program.setUniformValue("hudTexture", 1);

    program.setUniformValue("videoScale", videoScale);
    program.setUniformValue("hasVideo", int(hasVideo));
    program.setUniformValue("hasHUD", int(hasHUD));

    glBindVertexArray(vertexArray);

    glDrawArrays(GL_TRIANGLES, 0, 3);

    glBindVertexArray(0);

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);

    program.release();

    return true;

}
