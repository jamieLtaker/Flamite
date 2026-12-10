#include <vector>
#include <map>
#include <GL/glew.h>
#include <string>
#include <iostream>



class Brush {



public:
    // Static stuff
    static std::vector<Brush*> all_brushes;
    static Brush* selected_brush;

    // Constructors I guess
    Brush();
    ~Brush();
    static std::vector<Brush*> LoadBrushesFromBundle(const char* path);
    static Brush* BrushByName(std::string name);



    // Icon
    std::string iconPath;
    std::string name;
    std::string paintopid;
    std::string requiredBrushFile;
    std::string brushtipcdata;
    // Actual properties
    float size = 24.0f;
    float spacing = 0.1;
    float opacity = 1.0;
    float scatter = 1.0;
    float rotation = 1.0;
    std::string CompositeOp = "normal";


    // Internal utility


    void LineBrush(float x1, float x2, float y1, float y2);



private:
    std::vector<GLuint> textures;
    std::map<std::string, GLuint> texture_by_name;

    static Brush* BrushFromXML(const std::string& xml, std::map<std::string, std::vector<GLuint>>& texture_by_name_);
};