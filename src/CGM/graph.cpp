#include "KOS/KOS.h"
#include "KUI/KUI.h"

#include "graph.h"

void init_graph(lgfx::LGFX_Sprite *graph, KUI::Canvas *graph_canvas) {
    graph->setPsram(true);
    graph->setColorDepth(16);
    graph->createSprite(graph_w, graph_h);

    *graph_canvas = (KUI::Canvas) {.data = (uint16_t*) graph->getBuffer(), .width = graph_w, .height = graph_h};

    graph->drawCircle(graph_w/2, graph_h/2, 100, TFT_RED);
    graph->setTextColor(TFT_RED);
    graph->drawCenterString("Loading...", graph_w/2, graph_h/2, &fonts::FreeSans18pt7b);
    graph->setTextColor(TFT_WHITE);
}


void draw_axis(lgfx::LGFX_Sprite *graph, const char *h_labels, const char* v_labels) {
    graph->drawFastHLine(graph_w-axis_padding-axis_length, graph_h - axis_padding, axis_length, axis_color);
    graph->drawFastVLine(graph_w-axis_padding, graph_h-axis_padding-axis_length, axis_length, axis_color);

    int pixel_shift = axis_length/axis_divisions;


    for(int label = 0; label < axis_divisions; label++) {
        int total_shift = (label+1) * pixel_shift;

        int px = graph_w - axis_padding - total_shift;
        int py = graph_h - (axis_padding-1);

        graph->drawPixel(px, py, axis_color);   // По оси X засечки
        graph->drawCenterString(String(h_labels), px, py+5, label_font);
        h_labels = strchr(h_labels, '\0')+1;

        px = graph_w - (axis_padding-1);
        py = graph_h-axis_padding-total_shift;

        graph->drawPixel(px, py, axis_color);         // По оси Y засечки
        graph->drawCenterString(String(v_labels), px+10, py, label_font);
        v_labels = strchr(v_labels, '\0')+1;
    }
}

struct Graph_Point_t {
    float x;
    float y;
};

int compare_graph_points(const void* va, const void* vb) {
    Graph_Point_t *a = (Graph_Point_t*) va, *b = (Graph_Point_t*) vb;

    return (a->x > b->x) ? 1 : -1;
}

void draw_graph(lgfx::LGFX_Sprite *graph, struct Graph_Point_t points[], size_t n, uint16_t line_color) {
    int zx = axis_padding;
    int zy = graph_h - axis_padding;

    Graph_Point_t *pts = (Graph_Point_t*) malloc(n*sizeof(Graph_Point_t));

    memcpy(pts, points, n*sizeof(Graph_Point_t));

    qsort(pts, n, sizeof(Graph_Point_t), compare_graph_points);

    for(size_t i = 0; i < n; i++) {
        // USBSerial.printf("pts[%zu] x=%f y=%f\n", i, pts[i].x, pts[i].y);
        pts[i].x = graph_w - axis_padding - (pts[i].x * axis_length);
        pts[i].y = graph_h - axis_padding - (pts[i].y * axis_length);
    }

    for(size_t i = 0; i < n; i++) {
        if(i > 0) graph -> drawSmoothLine(pts[i-1].x, pts[i-1].y, pts[i].x, pts[i].y, line_color);

        // graph->drawCircle(pts[i].x, pts[i].y, 2, TFT_CYAN);
    }

    free(pts);
}

struct Sugar_Measurment_t {
    time_t time;
    int sugar;
};

int count_lines(FILE* log) {
    uint32_t lines = 0;
    int ascii;

    while ((ascii = fgetc(log)) != EOF) {
        // if(lines < 20) USBSerial.printf("[%c]\n", ascii);
        if (ascii == '\n') lines++;
    }

    rewind(log);
    return lines;
}

#include <inttypes.h>

Sugar_Measurment_t *parseTSV(const char *filename, int* lines) {
    FILE *log = fopen(filename, "r");
    if(!log) {
        USBSerial.printf("Cannot open file");
        return NULL;
    }
    
    *lines = count_lines(log);

    Sugar_Measurment_t *data = (Sugar_Measurment_t*) ps_malloc((*lines) * sizeof(Sugar_Measurment_t));
    if(!data) return NULL;

    for(int i = 0; i < (*lines); i ++) {
        fscanf(log, "%" SCNu64 " %d %*s", &(data[i].time), &(data[i].sugar));

        // USBSerial.printf("[%llu] -> [%d]\n", data[i].time, data[i].sugar);
    }

    fclose(log);

    return data;
}

int compare_sugar_points(const void* va, const void* vb) {
    Sugar_Measurment_t *a = (Sugar_Measurment_t*) va, *b = (Sugar_Measurment_t*) vb;

    return (a->time > b->time) ? 1 : -1;
}

int draw_sugar_graph(lgfx::LGFX_Sprite *graph, const char *filename, time_t now) {
    int lines;
    Sugar_Measurment_t *data = parseTSV(filename, &lines);

    if(!data) return -USBSerial.printf("TSV parsing error");

    qsort(data, lines, sizeof(Sugar_Measurment_t), compare_sugar_points);

    Sugar_Measurment_t min = {data[0].time,          INT32_MAX};
    Sugar_Measurment_t max = {data[lines-1].time,    INT32_MIN};

    char time_unit = 's';
    if(max.time - min.time > 5 * 60) {
        time_unit = 'm';
        if(max.time - min.time > 3 * 60 * 60) time_unit = 'h';
    }

    for(int i = 0; i < lines; i++) {
        if(min.sugar > data[i].sugar) min.sugar = data[i].sugar;
        if(max.sugar < data[i].sugar) max.sugar = data[i].sugar;
    }

    // max.time = now;

    char h_labels[128] = "";
    char v_labels[128] = "";

    char *hl = h_labels, *vl = v_labels;

    for(int i = 0; i < axis_divisions; i++) {
        int shift = 0;

        int v_value = min.sugar + ((i+1) * (max.sugar-min.sugar) / axis_divisions);
        int h_value =             ((i+1) * (max.time-min.time  ) / axis_divisions);

        sprintf(vl, "%d%n", v_value, &shift);
        vl += shift+1;   // Учесть \0

        switch(time_unit) {
            case 's':
                sprintf(hl, "%ds%n", h_value, &shift);
                break;
            case 'm':
                sprintf(hl, "%dm%n", h_value / 60, &shift);
                break;
            case 'h':
                sprintf(hl, "%.1fh%n", h_value/(60.0f*60.0f), &shift);
                break;
        }
        hl += shift + 1;
    }

    Graph_Point_t *points = (Graph_Point_t*) ps_malloc(lines * sizeof(Graph_Point_t));

    for(int i = 0; i < lines; i++) {
        points[i].x = ((float) (max.time - data[i].time)) / (max.time - min.time);
        points[i].y = ((float) (data[i].sugar - min.sugar)) / (max.sugar - min.sugar);
    }
    free(data);

    graph->clear(TFT_BLACK);

    draw_axis(graph, h_labels, v_labels);
    draw_graph(graph, points, lines, TFT_GREEN);
    
    free(points);

    return 0;
}

lgfx::LGFX_Sprite graph;