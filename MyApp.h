#pragma once

#include <AppCore/App.h>
#include <AppCore/Window.h>
#include <Ultralight/ImageSource.h>
#include <Ultralight/platform/Platform.h>
#include <Ultralight/platform/GPUDriver.h>

#include "DrawingLayer.h"
#include "Brush.h"
#include "Util.h"
#include "Project.h"
#include "BrushListController.h"

using namespace ultralight;

class MyApp : public WindowListener, public AppListener, public LoadListener {
public:
    MyApp();
    void Run();

    // Listeners
    void OnDOMReady(View* caller, uint64_t frame_id, bool is_main_frame, const String& url) override;
    void OnClose(Window* window) override;
    void OnUpdate() override;
    bool OnMouseEvent(Window* window, const MouseEvent& evt) override;

    static RefPtr<App> app_;
    static RefPtr<Window> window_;
    static RefPtr<Panel> panel_;
    static View* view_;
private:

    BrushListController* brushList_ = nullptr;
    Project* project = nullptr;

    // Canvas rect tracking
    float lower_x = 0.0f;
    float lower_y = 0.0f;
    float upper_x = 0.0f;
    float upper_y = 0.0f;

    float last_x_ = -1.0f;
    float last_y_ = -1.0f;
    bool isDrawing = false;

    // OpenGL objects (legacy / shared)
    RefPtr<Bitmap> canvas_bitmap;
    RefPtr<ImageSource> canvas_source;
    GLuint canvas_tex = 0;
    GLuint canvas_fbo = 0;
    const int W = 512, H = 512;

    void UpdateCanvasRect();
    void drawWrapped(float x, float y);
    void InitCanvas();
    void InitUltralightCanvas();
    bool InitDrawingContext();
};
