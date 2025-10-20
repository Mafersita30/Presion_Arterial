#include "filter.h"

#define ALPHA_DC 0.95f  // para el eliminador de DC

static float dc_est = 0.0f;

// Coeficientes del filtro Butterworth pasa banda (0.5–5 Hz, fs=100 Hz, orden 8)
static biquad_t filtros[NUM_SECCIONES] = {
    // Cada fila: {b0,b1,b2, a0=1, a1,a2}
    { {0.00028314f, 0.00056629f, 0.00028314f}, {1.0f, -1.57485105f, 0.63047374f}, {0}, {0} },
    { {1.0f, 2.0f, 1.0f},                      {1.0f, -1.73804677f, 0.82375220f}, {0}, {0} },
    { {1.0f, -2.0f, 1.0f},                     {1.0f, -1.93463887f, 0.93601971f}, {0}, {0} },
    { {1.0f, -2.0f, 1.0f},                     {1.0f, -1.97872756f, 0.97974598f}, {0}, {0} }
};

// Inicializa las memorias del filtro
void filter_init(void) {
    for (int i = 0; i < NUM_SECCIONES; i++) {
        for (int j = 0; j < 3; j++) {
            filtros[i].x[j] = 0.0f;
            filtros[i].y[j] = 0.0f;
        }
    }
}

// Procesa una muestra a través de todas las secciones
float filter_process(float sample) {
    float y = sample;
    for (int i = 0; i < NUM_SECCIONES; i++) {
        float out = filtros[i].b[0]*y +
                    filtros[i].b[1]*filtros[i].x[0] +
                    filtros[i].b[2]*filtros[i].x[1] -
                    filtros[i].a[1]*filtros[i].y[0] -
                    filtros[i].a[2]*filtros[i].y[1];

        filtros[i].x[1] = filtros[i].x[0];
        filtros[i].x[0] = y;
        filtros[i].y[1] = filtros[i].y[0];
        filtros[i].y[0] = out;

        y = out;
    }
    return y;
}

// Filtro paso alto simple para eliminar componente DC
float remove_dc(float x) {
    dc_est = ALPHA_DC * dc_est + (1.0f - ALPHA_DC) * x;
    return x - dc_est;
}