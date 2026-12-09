#include <AppCore/App.h>
#include <AppCore/Window.h>
#include <Ultralight/ImageSource.h>
#include <Ultralight/platform/Platform.h>
#include <Ultralight/platform/GPUDriver.h>
#include <iostream>
#include <vector>


#include "DrawingLayer.h"
#include "Brush.h"
#include "Util.h"
#include "Project.h"
#include "BrushListController.h"


using namespace ultralight;












class MyApp : public WindowListener, public AppListener, public LoadListener {
  RefPtr<App> app_;
  RefPtr<Window> window_;
  RefPtr<Panel> panel_;

  BrushListController *brushList_;
  Project *project;

public:
  void OnDOMReady(View* caller, uint64_t frame_id, bool is_main_frame,
                  const String& url) override  {

    Brush::LoadBrushesFromBundle("build/default.bundle");


    std::cout<<"Dom ready run" << std::endl;
    brushList_ = new BrushListController(panel_->view().get());

    brushList_->Populate();

  }
  MyApp() {
    app_ = App::Create();
    app_->set_listener(this);

    window_ = Window::Create(app_->main_monitor(), 1024, 768, false,
                             WindowFlags::Titled | WindowFlags::Resizable | WindowFlags::Hidden);
    window_->SetTitle("ImageSource Test");
    window_->set_listener(this);

    // Add the panel
    panel_ = window_->AddPanel();
    panel_->view()->set_load_listener(this);



    // After you've created the Ultralight window
Project::ultralightWindow = static_cast<GLFWwindow*>(window_->native_handle());

if (!Project::ultralightWindow) {
    std::cerr << "Failed to get Ultralight GLFW window\n";
}
    std::cout << "Captured Ultralight window: " << Project::ultralightWindow << "\n";
    // Context exists now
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

    project = new Project(512, 512);
    Util::active_project = project;

  }

  void OnClose(Window* window) override {
    app_->Quit();
  }

  void Run() {
    app_->Run();
  }

void OnUpdate() override {
        // Switch to drawing context
        glfwMakeContextCurrent(Project::drawingWindow);

        if (project->needsComposite) {
            project->Composite();
            project->UploadToUltralight();
            project->needsComposite = false;
        }

        // Switch back before Ultralight does its work
        glfwMakeContextCurrent(Project::ultralightWindow);

        // Ultralight will now call renderer->Update() + Render()
        // right after this function returns
    }

  float lower_x = 0.0f;
  float lower_y = 0.0f;
  float upper_x = 0.0f;
  float upper_y = 0.0f;

  void UpdateCanvasRect() {
    String script = "JSON.stringify(document.getElementById('canvas').getBoundingClientRect())";
    String result = panel_->view()->EvaluateScript(script);

    std::string json = result.utf8().data();  // or however you convert String → std::string

    auto getNumber = [&](const std::string& key) -> float {
      auto pos = json.find("\"" + key + "\":");
      if (pos == std::string::npos) return 0.0f;
      pos += key.length() + 3;  // skip "key":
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

    // Optional debug
    // std::cout << "Canvas rect: " << left << ", " << top
    //           << "  " << width << " x " << height << "\n";
  }


  float last_x_ = -1.0f;
  float last_y_ = -1.0f;
  bool isDrawing = false;

  bool OnMouseEvent(ultralight::Window* window, const ultralight::MouseEvent& evt) override {


    UpdateCanvasRect();
    float x = (evt.x - lower_x) * (512.0f / (upper_x - lower_x));
    float y = (1.0f - (evt.y - lower_y) / (upper_y - lower_y)) * (512.0f);

    if (evt.type == ultralight::MouseEvent::kType_MouseDown &&
        evt.button == ultralight::MouseEvent::kButton_Left) {
      isDrawing = true;
      last_x_ = x;
      last_y_ = y;
    }
    else if (evt.type == ultralight::MouseEvent::kType_MouseUp) {
      isDrawing = false;
      last_x_ = -1.0f;
    }
    else if (evt.type == ultralight::MouseEvent::kType_MouseMoved && isDrawing) {
        drawWrapped(x, y);
      last_x_ = x;
      last_y_ = y;
    }
    return true;  // let the event continue to the page
  }
private:


  // OpenGL objects

  RefPtr<Bitmap> canvas_bitmap;
  RefPtr<ImageSource> canvas_source;

  GLuint canvas_tex = 0;
  GLuint canvas_fbo = 0;
  const int W = 512, H = 512;


  void InitUltralightCanvas() {
    canvas_bitmap = Bitmap::Create(W, H, BitmapFormat::BGRA8_UNORM_SRGB);
    canvas_source = ImageSource::CreateFromBitmap(canvas_bitmap);
    ImageSourceProvider::instance().AddImageSource("canvas", canvas_source);
  }

  void drawWrapped(float x, float y) {
      glfwMakeContextCurrent(Project::drawingWindow);

      //layer->StampBrush(x, y, 24.0f, brush_tex);
      Brush::selected_brush->LineBrush(last_x_, last_y_, x, y);
      glfwMakeContextCurrent(Project::ultralightWindow);
  }



  void InitCanvas() {
    // Create texture + FBO (do this after you have a current GL context)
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

  bool InitDrawingContext() {
    if (!glfwInit()) return false;

    // Invisible window, just for the context
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    Project::drawingWindow = glfwCreateWindow(512, 512, "Drawing Context", nullptr, nullptr);
    if (!Project::drawingWindow) return false;

    glfwMakeContextCurrent(Project::drawingWindow);
    glewInit();   // or gladLoadGL, whichever you're using

    std::cout << "Drawing context: " << Project::drawingWindow << "\n";
    return true;
  }

};

int main() {
  MyApp app;
  app.Run();
  return 0;
}