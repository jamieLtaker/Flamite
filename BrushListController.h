#pragma once
#include <Ultralight/Ultralight.h>
#include <Ultralight/JS.h>
#include <string>
#include <vector>


class BrushListController {
public:
    BrushListController(ultralight::View* view);
  void Populate();

private:
  ultralight::View* view_ = nullptr;
  ultralight::js::API api_{"app"};   // becomes window.app
};