#include "Brush.h"
#include "Util.h"
#include "Project.h"
#include <cstdlib>
#include <time.h>
#include <filesystem>
#include <unordered_map>
#include <functional>
#include <cmath>

#include <fstream>
#include <sstream>
#include <filesystem>
#include <unistd.h>   // readlink
#include <limits.h>
#include <thread>
#include <algorithm>


#define LODEPNG_COMPILE_CPP
#include "lodepng.h"

#include "pugixml.hpp"



std::vector<Brush*> Brush::all_brushes;
Brush* Brush::selected_brush;






Brush::~Brush() {
}




Brush::Brush() {
    static int count = 0;

    Brush::all_brushes.push_back(this);
    if (count == 0) { // not yet static initialized
        Brush::selected_brush = this;
        srand(time(NULL));
    }
    count++;
}







std::string FindPngTextChunk(const std::string& filename, std::string header) {
    std::vector<unsigned char> png;
    std::vector<unsigned char> image; // we don't need the pixels
    unsigned w, h;
    lodepng::State state;

    // Load the file
    unsigned error = lodepng::load_file(png, filename);
    if (error) {
        std::cerr << "load_file error " << error << ": " << lodepng_error_text(error) << "\n";
        return "err";
    }

    // Decode (this also parses text chunks into state.info_png)
    error = lodepng::decode(image, w, h, state, png);
    if (error) {
        std::cerr << "decode error " << error << ": " << lodepng_error_text(error) << "\n";
        return "err";
    }

    // Regular text chunks (tEXt / zTXt)
    //std::cout << "Text chunks: " << state.info_png.text_num << "\n";
    for (size_t i = 0; i < state.info_png.text_num; i++) {
            if (state.info_png.text_keys[i] == header) {
                return state.info_png.text_strings[i];
            }
    }

    // International text chunks (iTXt) – this is often where the XML lives
    //std::cout << "iTXt chunks: " << state.info_png.itext_num << "\n";
    for (size_t i = 0; i < state.info_png.itext_num; i++) {
        if (state.info_png.itext_keys[i] == header) {
                return state.info_png.itext_strings[i];
            }
    }
    return std::string("dummy");
}


template<typename T>
T clamp(T v, T lo, T hi) { return std::max(lo, std::min(v, hi)); }


GLuint generateOpenGLTextureFromKritaBrushCData(
    const std::string& cdataXml,
    int* outWidth = nullptr,
    int* outHeight = nullptr)
{
    pugi::xml_document doc;
    pugi::xml_parse_result result = doc.load_string(cdataXml.c_str());
    if (!result) {
        // Invalid XML
        return 0;
    }

    pugi::xml_node brush = doc.child("Brush");
    if (!brush || std::string(brush.attribute("type").as_string()) != "auto_brush") {
        return 0; // only auto_brush is supported here
    }

    pugi::xml_node mask = brush.child("MaskGenerator");
    if (!mask) return 0;

    // ---- Extract parameters ----
    float diameter  = mask.attribute("diameter").as_float(40.0f);
    float ratio     = mask.attribute("ratio").as_float(1.0f);
    float hfade     = mask.attribute("hfade").as_float(1.0f);
    float vfade     = mask.attribute("vfade").as_float(1.0f);
    int   spikes    = mask.attribute("spikes").as_int(2);
    std::string type = mask.attribute("type").as_string("circle");
    std::string id   = mask.attribute("id").as_string("default");
    bool antialias  = mask.attribute("antialiasEdges").as_bool(true);

    // Density / randomness are applied later by the stamp, not in the base mask
    // float density    = brush.attribute("density").as_float(1.0f);
    // float randomness = brush.attribute("randomness").as_float(0.0f);

    // Texture size (make it a bit larger than diameter for filtering)
    int size = static_cast<int>(std::ceil(diameter * 1.25f));
    if (size < 4) size = 4;
    if (size % 2 == 1) size++; // even is nicer for centering

    int width  = size;
    int height = size;

    if (outWidth)  *outWidth  = width;
    if (outHeight) *outHeight = height;

    std::vector<uint8_t> pixels(width * height, 0);

    const float cx = (width  - 1) * 0.5f;
    const float cy = (height - 1) * 0.5f;
    const float radiusX = diameter * 0.5f;
    const float radiusY = radiusX * ratio;

    const bool isCircle = (type == "circle");

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            float dx = x - cx;
            float dy = y - cy;

            float value = 0.0f;

            if (isCircle) {
                // Normalized distance
                float nx = dx / radiusX;
                float ny = dy / radiusY;
                float dist = std::sqrt(nx * nx + ny * ny);

                if (dist <= 1.0f) {
                    if (id == "default" || id.empty()) {
                        // Default mask: linear fade controlled by hfade/vfade
                        // Approximate Krita's default generator
                        float fade = std::min(hfade, vfade); // simple version
                        if (fade >= 1.0f) {
                            value = 1.0f;
                        } else {
                            float edge = 1.0f - fade;
                            if (dist <= edge) value = 1.0f;
                            else value = 1.0f - (dist - edge) / (1.0f - edge);
                        }
                    } else {
                        // Soft / Gaussian fallback: simple smoothstep
                        float t = 1.0f - dist;
                        value = t * t * (3.0f - 2.0f * t);
                    }
                }
            } else {
                // Rectangle
                float nx = std::abs(dx) / radiusX;
                float ny = std::abs(dy) / radiusY;
                if (nx <= 1.0f && ny <= 1.0f) {
                    float edgeX = 1.0f - hfade;
                    float edgeY = 1.0f - vfade;
                    float fx = (nx <= edgeX) ? 1.0f : 1.0f - (nx - edgeX) / (1.0f - edgeX);
                    float fy = (ny <= edgeY) ? 1.0f : 1.0f - (ny - edgeY) / (1.0f - edgeY);
                    value = std::min(fx, fy);
                }
            }

            // Spikes (simple polar modulation for circle)
            if (isCircle && spikes > 2 && value > 0.0f) {
                float angle = std::atan2(dy, dx);
                float spikeMod = 0.5f + 0.5f * std::cos(angle * spikes);
                value *= (0.7f + 0.3f * spikeMod); // mild effect
            }

            value = clamp(value, 0.0f, 1.0f);
            pixels[y * width + x] = static_cast<uint8_t>(value * 255.0f);
        }
    }

    // ---- Upload to OpenGL ----
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, width, height, 0,
                 GL_RED, GL_UNSIGNED_BYTE, pixels.data());

    glBindTexture(GL_TEXTURE_2D, 0);

    return tex;
}

Brush* Brush::BrushFromXML(const std::string& xml, std::map<std::string, std::vector<GLuint>>& texture_by_name_) {
    // NOTE: this does NOT apply textures to it-- That part is done in the LoadBrushesFromBundle

    Brush* brush = nullptr;

    pugi::xml_document doc;
    pugi::xml_parse_result result = doc.load_string(xml.c_str());

    if (!result) {
        std::cerr << "XML parse error: " << result.description() << "\n";
        return brush;
    }

    pugi::xml_node preset = doc.child("Preset");



    std::string paintopid_ = preset.attribute("paintopid").as_string();

    // TODO: get subclass based on paintopid
    brush = new Brush();


    brush->name = preset.attribute("name").as_string();
    brush->paintopid = paintopid_;
    //std::cout << brush->name << " is " << brush->paintopid << std::endl;

    if(paintopid_ == "paintbrush")
        brush->iconPath = "silk/pencil.png";

    else if(paintopid_ == "hairybrush")
        brush->iconPath = "silk/paintbrush.png";

    else if(paintopid_ == "colorsmudge")
        brush->iconPath = "silk/page_white_swoosh.png";

    else if(paintopid_ == "hatchingbrush")
        brush->iconPath = "silk/shading.png";

    else if(paintopid_ == "tangentnormal")
        brush->iconPath = "silk/vector.png";

    else if(paintopid_ == "spraybrush")
        brush->iconPath = "silk/sport_shuttlecock.png";

    else if(paintopid_ == "filter")
        brush->iconPath = "silk/contrast.png";

    else
        brush->iconPath = "silk/exclamation.png";


    std::unordered_map<std::string, std::function<void(const char*)>> setters = {
        {"SpacingValue", [brush](const char* v) { brush->spacing = std::stof(v); }},
        {"OpacityValue", [brush](const char* v) { brush->opacity = std::stof(v); }},
        {"SizeValue",    [brush](const char* v) { brush->size    = std::stof(v); }},
        {"ScatterValue", [brush](const char* v) { brush->scatter = std::stof(v); }},
        {"RotationValue",[brush](const char* v) { brush->rotation= std::stof(v); }},
        {"requiredBrushFile", [brush](const char* v) {brush->requiredBrushFile = v;}},
        {"brush_definition", [brush](const char* v) {brush->brushtipcdata = v;}},
    };

    for (pugi::xml_node param : preset.children()) {
        std::string param_name = param.attribute("name").as_string();

        if (brush->name == "f)_Dry_Roller") {
            //std::cout << param_name << " = " << param.child_value() << "\n";
        }

        auto it = setters.find(param_name);
        if (it != setters.end()) {
            it->second(param.child_value());   // or param.attribute("value").as_string()
        }
    }

    if (brush->requiredBrushFile == "") {
        GLuint tip = generateOpenGLTextureFromKritaBrushCData(brush->brushtipcdata);
        //std::cout << brush->brushtipcdata << std::endl;
        brush->textures = {tip};
    } else {
        //std::cout << brush->name << ": " << brush->requiredBrushFile << std::endl;
        brush->textures = texture_by_name_[brush->requiredBrushFile];
    }

    return brush;
}



std::vector<Brush*> Brush::LoadBrushesFromBundle(const char* path) {

    std::vector<Brush*> vec;
    std::map<std::string, std::vector<GLuint>> texture_by_name_ ;


    std::filesystem::path inDir = std::string(path);
    srand(time(NULL));
    std::filesystem::path outDir = std::filesystem::temp_directory_path() / "myapp_brushes" / std::to_string(std::rand());
    //std::cout << "Extracting bundle...\n";
    if (!Util::ExtractBundle(inDir, outDir)) {
      std::cout << "Could not extract bundle.\n";
      return vec;
    }
    //std::cout << "Extracted.\n";



    for (const auto & entry : std::filesystem::directory_iterator(outDir / "brushes")) {
        //std::cout << entry.path() << std::endl;
        glfwMakeContextCurrent(Project::drawingWindow);  // your hidden window
        texture_by_name_[entry.path().filename().string()] = Util::LoadTextureVec(entry.path());
    }
    std::cout << "err1." << std::endl;


  std::cout << "Extract done" << std::endl;  // flush
//std::this_thread::sleep_for(std::chrono::milliseconds(1000));



    // Iterating through brushes
    for (const auto & entry : std::filesystem::directory_iterator(outDir / "paintoppresets")) {
        std::filesystem::path epath = entry.path();
        std::string preset = FindPngTextChunk(epath, "preset");

        Brush *brush = Brush::BrushFromXML(preset, texture_by_name_);


        vec.push_back(brush);
        //std::cout << "Added brush: " << brush->name << " (total " << vec.size() << ")\n";
    }
    //std::cout << "Reached end" << std::endl;

    return vec;
}








Brush* Brush::BrushByName(std::string name_) {
    for (int i = 0; i < all_brushes.size(); i++) {
        Brush* brush = all_brushes[i];
        if (brush->name == name_) {
            return brush;
        }
    }
    return nullptr;
}






float accumulator = 0.0;
void Brush::LineBrush(float x1, float y1, float x2, float y2) {
  float wx = x2 - x1;
  float wy = y2 - y1;
  float length = std::max(sqrt(wx * wx + wy * wy), 0.1);
  float nx = wx / length;
  float ny = wy / length;

  // Perpendicular vector
  float px = -ny;
  float py = nx;

  accumulator += length;
  float trueSpacing = spacing * size;
  int i = 0;
  while (accumulator > trueSpacing) {

    float vx = x1 + nx * trueSpacing * i;
    float vy = y1 + ny * trueSpacing * i;

    if (scatter > 0.0) {
      float offset = ((std::rand() / (float)RAND_MAX) * 2.0f - 1.0f) * scatter * size * 0.5;
      vx += px * offset;
      vy += py * offset;

    }

    GLuint tex = 0;
    if (textures.size() > 0) {
      tex = textures[std::rand() % textures.size()];
      //std::cout<< tex;
    }
    Util::active_project->active_layer->StampBrush(vx, vy, size * 2.0, tex, opacity);
    accumulator -= trueSpacing;
    i++;
  }
  Util::active_project->needsComposite = true;
}