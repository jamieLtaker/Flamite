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


Brush* Brush::BrushFromXML(const std::string& xml) {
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



    std::unordered_map<std::string, std::function<void(const char*)>> setters = {
        {"SpacingValue", [brush](const char* v) { brush->spacing = std::stof(v); }},
        {"OpacityValue", [brush](const char* v) { brush->opacity = std::stof(v); }},
        {"SizeValue",    [brush](const char* v) { brush->size    = std::stof(v); }},
        {"ScatterValue", [brush](const char* v) { brush->scatter = std::stof(v); }},
        {"RotationValue",[brush](const char* v) { brush->rotation= std::stof(v); }},
        {"requiredBrushFile", [brush](const char* v) {brush->requiredBrushFile = v;}},
        {"CompositeOp", [brush](const char* v) {brush->CompositeOp = v;}},
    };

    for (pugi::xml_node param : preset.children()) {
        std::string param_name = param.attribute("name").as_string();

        if (brush->name == "Pencil_HB") {
            //std::cout << param_name << " = " << param.child_value() << "\n";
        }

        auto it = setters.find(param_name);
        if (it != setters.end()) {
            it->second(param.child_value());   // or param.attribute("value").as_string()
        }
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
std::this_thread::sleep_for(std::chrono::milliseconds(1000));



    // Iterating through brushes
    for (const auto & entry : std::filesystem::directory_iterator(outDir / "paintoppresets")) {
        std::filesystem::path epath = entry.path();
        std::string preset = FindPngTextChunk(epath, "preset");

        Brush *brush = Brush::BrushFromXML(preset);

        brush->textures = texture_by_name_[brush->requiredBrushFile];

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
  float trueSpacing = spacing * size * 0.5;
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
    }
    Util::active_project->active_layer->StampBrush(vx, vy, size * 2.0, tex, 0.4);
    accumulator -= trueSpacing;
    i++;
  }
  Util::active_project->needsComposite = true;
}