#include "Project.h"
#include <Ultralight/Ultralight.h>
#include <Ultralight/DOM.h>
#include <iostream>
#include <fstream>
#include "Util.h"
#include "MyApp.h"
extern "C" {
#include <openpsd/psd.h>
#include <openpsd/psd_stream.h>
#include <openpsd/psd_error.h>
}
GLFWwindow* Project::drawingWindow = nullptr;
GLFWwindow* Project::ultralightWindow = nullptr;

void Project::InitShaders() {


  /// Usage
  auto exeDir = Util::GetExecutableDir();
  auto shaderPath = exeDir / "shaders";
  compositeShader_ = Util::LoadShaderProgram(
    (shaderPath / "basic.vert").c_str(),
    (shaderPath / "basic.frag").c_str()
  );
}

// Loads a PSD/PSB from disk and returns the parsed document.
// Returns nullptr on failure. Caller must free with psd_document_free().
psd_document_t* loadPSDFromPath(const std::string& path)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) return nullptr;

    auto size = static_cast<size_t>(file.tellg());
    if (size == 0) return nullptr;

    file.seekg(0);
    std::vector<uint8_t> buffer(size);
    if (!file.read(reinterpret_cast<char*>(buffer.data()), size))
        return nullptr;

    psd_stream_t* stream = psd_stream_create_buffer(nullptr, buffer.data(), buffer.size());
    if (!stream) return nullptr;

    psd_status_t status = PSD_OK;
    psd_document_t* doc = psd_parse_ex(stream, nullptr, &status);

    psd_stream_destroy(stream);   // stream is no longer needed after parse

    if (status != PSD_OK || !doc) {
        if (doc) psd_document_free(doc);
        return nullptr;
    }

    return doc;
}

void Project::LoadProject(const std::string& path) {
  psd_document_t* doc = loadPSDFromPath(path);

  int32_t layerCount = 0;
  psd_document_get_layer_count(doc, &layerCount);


    for (int32_t i = 0; i < layerCount; ++i) {
      // --- Name (UTF-8) ---
      const uint8_t* name = nullptr;
      size_t nameLen = 0;
      psd_document_get_layer_name(doc, i, &name, &nameLen);
      // name is valid only while the document lives

      // --- Bounds (document coordinates) ---
      int32_t top, left, bottom, right;
      psd_document_get_layer_bounds(doc, i, &top, &left, &bottom, &right);
      int width  = right - left;
      int height = bottom - top;

      // --- Opacity (0–255) and flags ---
      uint8_t opacity = 0, flags = 0;
      psd_document_get_layer_properties(doc, i, &opacity, &flags);
      // flags bit meanings (Photoshop):
      // bit 0 = transparency protected
      // bit 1 = visible (0 = visible, 1 = hidden)  ← note inverted
      // bit 2 = obsolete
      // bit 3 = irrelevant to pixel data
      // bit 4 = pixel data irrelevant to appearance
      bool isVisible = (flags & 0x02) == 0;

      // --- Blend mode (4-byte codes) ---
      uint32_t blendSig = 0, blendKey = 0;
      psd_document_get_layer_blend_mode(doc, i, &blendSig, &blendKey);
      // Common keys: 'norm', 'mul ', 'scrn', 'over', 'add ', etc.
      // Signature is almost always '8BIM'

      // --- Layer type / features (optional) ---
      psd_layer_type_t layerType = PSD_LAYER_TYPE_EMPTY;
      psd_document_get_layer_type(doc, i, &layerType);

      psd_layer_features_t features = {};
      psd_document_get_layer_features(doc, i, &features);

      // --- Channel count (optional) ---
      size_t channelCount = 0;
      psd_document_get_layer_channel_count(doc, i, &channelCount);
  }
}

Project::Project(int width, int height)
  : width_(width), height_(height) {



  bitmap_ = ultralight::Bitmap::Create(width_, height_,
                                       ultralight::BitmapFormat::BGRA8_UNORM_SRGB);
  source_ = ultralight::ImageSource::CreateFromBitmap(bitmap_);
  ultralight::ImageSourceProvider::instance().AddImageSource("canvas", source_);

  InitShaders();
  InitCompositeGL();

  DrawingLayer* firstLayer = new DrawingLayer(width, height);
    layers.push_back(firstLayer);
    active_layer = firstLayer;
}



void Project::UpdateLayerList() {
      if (!MyApp::view_
      ) {  // or however you actually store it
        std::cout << "No view!\n";
        return;
    }

  ultralight::dom::Document document(MyApp::view_);
  auto list = document.getElementById("layerList");


  for (DrawingLayer *layer : layers) {
    auto item = document.createElement("li");
    item.className = "brushListItem";

      auto btn = document.createElement("button");
      item.appendChild(btn);

        auto img = document.createElement("img");
        img.setAttribute("class", "layerIcon");
        btn.appendChild(img);

        auto span = document.createElement("span");
        span.textContent = layer->name;
        btn.appendChild(span);

    btn.addEventListener("click", [this, layer](ultralight::dom::Event) {
        std::cout << "Clicked layer " << std::endl;
        active_layer = layer;
    });

    list.appendChild(item);
  }
}




void Project::InitCompositeGL() {
  // Composite texture + FBO
  glGenTextures(1, &compositeTexture_);
  glBindTexture(GL_TEXTURE_2D, compositeTexture_);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width_, height_, 0,
               GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

  glGenFramebuffers(1, &compositeFBO_);
  glBindFramebuffer(GL_FRAMEBUFFER, compositeFBO_);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                         GL_TEXTURE_2D, compositeTexture_, 0);

  if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
    std::cerr << "Composite FBO incomplete\n";
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0);

  // Full-screen quad for compositing
  float quad[] = {
    -1.f, -1.f,  0.f, 0.f,
     1.f, -1.f,  1.f, 0.f,
     1.f,  1.f,  1.f, 1.f,
    -1.f,  1.f,  0.f, 1.f
  };
  unsigned int indices[] = { 0, 1, 2, 0, 2, 3 };

  glGenVertexArrays(1, &compositeVAO_);
  glGenBuffers(1, &compositeVBO_);
  glGenBuffers(1, &compositeEBO_);

  glBindVertexArray(compositeVAO_);
  glBindBuffer(GL_ARRAY_BUFFER, compositeVBO_);
  glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, compositeEBO_);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
  glEnableVertexAttribArray(1);

  glBindVertexArray(0);
}




void Project::Composite() {
    glBindFramebuffer(GL_FRAMEBUFFER, compositeFBO_);
    glViewport(0, 0, width_, height_);
    glClearColor(1.0f, 1.0f, 1.0f, 1.0f); // paper white
    glClear(GL_COLOR_BUFFER_BIT);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Bind your composite shader (the one that samples texture unit 0
    // and multiplies by a uniform float opacity)
    //GLuint compositeShader_ = DrawingLayer::program_;
    glUseProgram(compositeShader_);

    for (DrawingLayer* layer : layers) {
        //if (!layer || !layer->IsVisible()) continue;

        float opacity = 1.0;//layer->GetOpacity();
        //if (opacity <= 0.0f) continue;

        // Bind the layer's texture
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, layer->GetTexture());

        // Set opacity uniform
        //glUniform1f(opacityLoc_, opacity);

        // Draw full-screen quad
        glBindVertexArray(compositeVAO_);
        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
    }

    glBindVertexArray(0);
    glUseProgram(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Project::UploadToUltralight() {
  std::vector<uint8_t> pixels(width_ * height_ * 4);

  glBindTexture(GL_TEXTURE_2D, compositeTexture_);
  glGetTexImage(GL_TEXTURE_2D, 0, GL_BGRA, GL_UNSIGNED_BYTE, pixels.data());

  auto locked = bitmap_->LockPixelsSafe();
  memcpy(locked.data(), pixels.data(), pixels.size());
  source_->Invalidate();
}
