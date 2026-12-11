#include "MyApp.h"
#include <iostream>

RefPtr<App> MyApp::app_ = nullptr;
RefPtr<Window> MyApp::window_ = nullptr;
RefPtr<Panel> MyApp::panel_ = nullptr;
View* MyApp::view_ = nullptr;

MyApp::MyApp() {
    app_ = App::Create();
    app_->set_listener(this);

    window_ = Window::Create(app_->main_monitor(), 1024, 768, false,
                             WindowFlags::Titled | WindowFlags::Resizable | WindowFlags::Hidden);
    window_->SetTitle("Flamite");
    window_->set_listener(this);

    panel_ = window_->AddPanel();
    view_ = panel_->view().get();
    panel_->view()->set_load_listener(this);

    Project::ultralightWindow = static_cast<GLFWwindow*>(window_->native_handle());
    if (!Project::ultralightWindow) {
        std::cerr << "Failed to get Ultralight GLFW window\n";
    }
    std::cout << "Captured Ultralight window: " << Project::ultralightWindow << "\n";

    GLenum err = glewInit();
    if (err != GLEW_OK) {
        std::cerr << "glewInit failed: " << glewGetErrorString(err) << "\n";
        return;
    }
    std::cout << "OpenGL " << glGetString(GL_VERSION) << "\n";

    InitCanvas();
    if (!InitDrawingContext()) {
        std::cout << "Failed to init drawing context" << std::endl;
    }

    InitUltralightCanvas();

    panel_->view()->LoadURL("file:///index.html");
    window_->ShowWhenReady();

    project = new Project(1920, 1028);
    //project = new Project(512, 512);
    Util::active_project = project;
}

void MyApp::Run() {
    app_->Run();
}

void MyApp::OnDOMReady(View* caller, uint64_t frame_id, bool is_main_frame, const String& url) {
    Brush::LoadBrushesFromBundle("build/default.bundle");
    std::cout << "Dom ready run" << std::endl;

    brushList_ = new BrushListController(panel_->view().get());
    brushList_->Populate();

    project->LoadProject("build/test.psd");

    project->UpdateLayerList();
}

void MyApp::OnClose(Window* window) {
    app_->Quit();
}

void MyApp::OnUpdate() {
    glfwMakeContextCurrent(Project::drawingWindow);

    if (project && project->needsComposite) {
        project->Composite();
        project->UploadToUltralight();
        project->needsComposite = false;
    }

    glfwMakeContextCurrent(Project::ultralightWindow);
}

void MyApp::UpdateCanvasRect() {
    String script = "JSON.stringify(document.getElementById('canvas').getBoundingClientRect())";
    String result = panel_->view()->EvaluateScript(script);
    std::string json = result.utf8().data();

    auto getNumber = [&](const std::string& key) -> float {
        auto pos = json.find("\"" + key + "\":");
        if (pos == std::string::npos) return 0.0f;
        pos += key.length() + 3;
        return std::stof(json.substr(pos));
    };

    float left   = getNumber("left");
    float top    = getNumber("top");
    float width  = getNumber("width");
    float height = getNumber("height");

    lower_x = left;
    lower_y = top;
    upper_x = left + width;
    upper_y = top + height;
}

bool MyApp::OnMouseEvent(Window* window, const MouseEvent& evt) {
    UpdateCanvasRect();

    float x = (evt.x - lower_x) * (Util::active_project->width_ / (upper_x - lower_x));
    float y = (1.0f - (evt.y - lower_y) / (upper_y - lower_y)) * Util::active_project->height_;

    if (evt.type == MouseEvent::kType_MouseDown && evt.button == MouseEvent::kButton_Left) {
        isDrawing = true;
        last_x_ = x;
        last_y_ = y;
    }
    else if (evt.type == MouseEvent::kType_MouseUp) {
        isDrawing = false;
        last_x_ = -1.0f;
    }
    else if (evt.type == MouseEvent::kType_MouseMoved && isDrawing) {
        drawWrapped(x, y);
        last_x_ = x;
        last_y_ = y;
    }
    return true;
}

void MyApp::drawWrapped(float x, float y) {
    glfwMakeContextCurrent(Project::drawingWindow);
    if (Brush::selected_brush) {
        Brush::selected_brush->LineBrush(last_x_, last_y_, x, y);
    }
    glfwMakeContextCurrent(Project::ultralightWindow);
}

void MyApp::InitUltralightCanvas() {
    canvas_bitmap = Bitmap::Create(W, H, BitmapFormat::BGRA8_UNORM_SRGB);
    canvas_source = ImageSource::CreateFromBitmap(canvas_bitmap);
    ImageSourceProvider::instance().AddImageSource("canvas", canvas_source);
}

void MyApp::InitCanvas() {
    glGenTextures(1, &canvas_tex);
    glBindTexture(GL_TEXTURE_2D, canvas_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glGenFramebuffers(1, &canvas_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, canvas_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, canvas_tex, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    InitUltralightCanvas();
}

bool MyApp::InitDrawingContext() {
    if (!glfwInit()) return false;

    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    Project::drawingWindow = glfwCreateWindow(512, 512, "Drawing Context", nullptr, nullptr);
    if (!Project::drawingWindow) return false;

    glfwMakeContextCurrent(Project::drawingWindow);
    glewInit();

    std::cout << "Drawing context: " << Project::drawingWindow << "\n";
    return true;
}
