#include "KOS/KOS.h"
#include "KUI/KUI.h"

const int graph_w = 230;
const int graph_h = 230;

const int axis_padding = +25;
const int axis_length = 190;
const int axis_divisions = 6; // Количество меток на осях
const uint16_t axis_color = TFT_LIGHTGRAY;
const lgfx::v1::IFont *const label_font = &lgfx::fonts::Font0;

void init_graph(lgfx::LGFX_Sprite *graph, KUI::Canvas *graph_canvas);
int draw_sugar_graph(lgfx::LGFX_Sprite *graph, const char *filename, time_t now);