#include "BrushListController.h"
#include "Project.h"
#include <Ultralight/DOM.h>
#include <iostream>
#include "Brush.h"

BrushListController::BrushListController(ultralight::View* view) {
  view_ = view;
/*
  // Still bind the JS function in case you want it,
  // but we can also handle clicks purely in C++
  api_["selectBrush"] = [](std::string name) {
      Brush::selected_brush = Brush::BrushByName(name);
  };
  api_.AttachTo(view_);*/
}

void BrushListController::Populate() {
  if (!view_) {std::cout<<"AAAA2"; return;}

  ultralight::dom::Document document(view_);
  auto list = document.getElementById("brushList");
  if (!list) {std::cout<<"AAAA"; return;}


  std::cout << Brush::all_brushes.size() << std::endl;


  list.innerHTML = "";

  for (Brush *brush : Brush::all_brushes) {
    auto item = document.createElement("li");
    item.className = "brushListItem";

    auto btn = document.createElement("button");

    btn.textContent = brush->name;
    item.appendChild(btn);

    btn.addEventListener("click", [brush](ultralight::dom::Event) {
      std::cout << "Clicked: " << brush->name << "\n";
        if (brush)
            Brush::selected_brush = brush;  // or however you switch
    });

    list.appendChild(item);
  }
}