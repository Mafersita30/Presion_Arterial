#ifndef FILTER_H
#define FILTER_H

#include <stdint.h>

#define NUM_SECCIONES 4  // 4 biquads = filtro de 8º orden (Butterworth pasa banda)
#define FS_HZ 100.0f     // Frecuencia de muestreo en Hz

// Estructura para una sección biquad
typedef struct {
    float b[3];  // coeficientes del numerador
    float a[3];  // coeficientes del denominador
    float x[3];  // muestras anteriores (entrada)
    float y[3];  // muestras anteriores (salida)
} biquad_t;

// Inicialización de los biquads
void filter_init(void);

// Procesa una muestra
float filter_process(float sample);

// Elimina componente DC en tiempo real (opcional)
float remove_dc(float x);

#endif