#include "algorithm.h"
#include <math.h>
#include <stdbool.h>


#include <stdlib.h> // Para baseling

double time_array[BUFFER_SIZE];

#define DEBUG true
#define MINIMUM_RATIO 0.3

//Apenas inicia o array de tiempo.
void init_time_array()
{
	double time = 0;
	for(int i = 0; i < BUFFER_SIZE; i++){
		time_array[i] = time;
		time += DELAY_AMOSTRAGEM / 1000.0;
	}
}


void remove_dc_part(int32_t *ir_buffer, int32_t *red_buffer, uint64_t *ir_mean, uint64_t *red_mean)
{
	*ir_mean = 0;
	*red_mean = 0;
	for(int i = 0; i < BUFFER_SIZE; i++){
		*ir_mean += ir_buffer[i];
	    *red_mean += red_buffer[i];
	}

	*ir_mean = *ir_mean / (BUFFER_SIZE);
	*red_mean = *red_mean / (BUFFER_SIZE);

	for(int i = 0; i < BUFFER_SIZE; i++){
		red_buffer[i] = red_buffer[i] - *red_mean;
		ir_buffer[i] = ir_buffer[i] - *ir_mean;
	}
}


void remove_trend_line(int32_t *buffer)
{
	double a = 0;
	double b = 0;

	calculate_linear_regression(&a, &b, buffer);

	/*
	printf("angualar coef = %f\n", a);
	printf("linear coef = %f\n", b);
*/
	double time = 0;
	for(int i = 0; i < BUFFER_SIZE; i++){
		buffer [i] = ((buffer[i] + (-a * time)) - b);
		time += DELAY_AMOSTRAGEM / 1000.0;
	}
}


//calcula a regressãoi linear. fonte = https://www.statisticshowto.com/probability-and-statistics/regression-analysis/find-a-linear-regression-equation/
void calculate_linear_regression(double *angular_coef, double *linear_coef, int32_t *data)
{
	int64_t sum_of_y = sum_of_elements(data);
	double sum_of_x = 325.12; //Automatizar...
	double sum_of_x2 = somatoria_x2();
	double sum_of_xy = sum_of_xy_elements(data);
	double sum_of_x_squared = (sum_of_x * sum_of_x);

	double temp = (sum_of_xy - (sum_of_x * sum_of_y) / BUFFER_SIZE);
	double temp2 = (sum_of_x2 - (sum_of_x_squared / BUFFER_SIZE));

	*angular_coef = temp/temp2;
	*linear_coef = ((sum_of_y/BUFFER_SIZE) - (*angular_coef*(sum_of_x/BUFFER_SIZE)));
}


/*Esta equação calcula a correlação entre duas amostras
 * Sample correlation coefficient
 * https://www.statisticshowto.com/probability-and-statistics/correlation-coefficient-formula/
 */
double correlation_datay_datax(int32_t *data_red, int32_t *data_ir)
{

	double correlation = 0;
	double x_mean = 0;
	double y_mean = 0;
	double volatile sum_of_x = 0;
	double volatile sum_of_y = 0;
	double sum_of_x_minus_xmean2 = 0;
	double sum_of_y_minus_ymean2 = 0;
	double covar_xy = 0;  //Covariância de XY
	double sx = 0;  //desvio padrão X
	double sy = 0;  //Desvião padrão de Y

	for(int i = 0; i < BUFFER_SIZE; i++){
		sum_of_x += data_red[i];
		sum_of_y += data_ir[i];
	}
	x_mean = sum_of_x / BUFFER_SIZE;
	y_mean = sum_of_y / BUFFER_SIZE;

	for(int i = 0; i < BUFFER_SIZE; i++){
		sum_of_x_minus_xmean2 += ((data_red[i] - x_mean)*(data_red[i] - x_mean));
		sum_of_y_minus_ymean2 += ((data_ir[i] - y_mean)*(data_ir[i] - y_mean));
		covar_xy += ((data_red[i] - x_mean)*(data_ir[i] - y_mean));
	}
	sx = sqrt(sum_of_x_minus_xmean2 / (BUFFER_SIZE)); //desvio padrão de x
	sy = sqrt(sum_of_y_minus_ymean2 / (BUFFER_SIZE)); //devio padrão de y
	covar_xy = (covar_xy / (BUFFER_SIZE));


	correlation = (covar_xy / (sx * sy));

	return correlation;
}

double spo2_measurement(int32_t *ir_data, int32_t *red_data, uint64_t ir_mean, uint64_t red_mean)
{
	double Z = 0;
	double SpO2;
	double ir_rms = rms_value(ir_data);
	double red_rms = rms_value(red_data);


	if (ir_rms < 50 || red_rms < 50 || ir_mean < 50 || red_mean < 50) {
    	printf("Muestra inválida. Dedo no presente o mala señal.\n");
		SpO2 = 0;
    	return SpO2;
	}
	else{
		Z = (red_rms/red_mean) / (ir_rms/ir_mean);
		printf("red_rms %f\n", red_rms);
		printf("ir_rms %f\n", ir_rms);
		printf("Z %f\n", Z);

	//SpO2 = (49.7*Z);
	SpO2 = (-45.06*Z + 30.354)*Z + 94.845;
	return SpO2;
	}

/*
	Z = (red_rms/red_mean) / (ir_rms/ir_mean);
	printf("red_rms %f\n", red_rms);
	printf("ir_rms %f\n", ir_rms);
	printf("Z %f\n", Z);

	//SpO2 = (49.7*Z);
	SpO2 = (-45.06*Z + 30.354)*Z + 94.845;
	return SpO2;
	*/
}

#define WINDOW_SIZE 5
int calculate_heart_rate(int32_t *ir_data, double *r0, double *auto_correlationated_data)
{
	double auto_correlation_result;
	double resultado = 333;
	int32_t filtered_ir_data[BUFFER_SIZE] = {0};  // Buffer para almacenar la señal filtrada

	// FILTRO: media móvil de ventana deslizante
	
	for (int i = 0; i < BUFFER_SIZE - WINDOW_SIZE; i++) {
		int32_t sum = 0;
		for (int j = 0; j < WINDOW_SIZE; j++) {
			sum += ir_data[i + j];
		}
		filtered_ir_data[i] = sum / WINDOW_SIZE;
}

	double auto_coorelation_0 = auto_correlation_function(filtered_ir_data, 0);
	//double auto_coorelation_0 = auto_correlation_function(ir_data, 0);
	*r0 = auto_coorelation_0;
	printf("R0 %f\n", *r0);
	double biggest_value = 0;
	int biggest_value_index = 0;
	double division;


	for(float i = 0; i < 125; i++){
		auto_correlation_result = auto_correlation_function(filtered_ir_data, i);
		//auto_correlation_result = auto_correlation_function(ir_data, i);
		division = auto_correlation_result/auto_coorelation_0;
		if (division > 1.0) division = 1.0;
		auto_correlationated_data[(int)i] = division;

		if(i > 10){
			if(division > MINIMUM_RATIO){
				if(biggest_value < division){
					biggest_value = division;
					biggest_value_index = i;
					continue;
				}

				resultado = ((1 / (biggest_value_index * (DELAY_AMOSTRAGEM / 1000.0))) * 60);
#if !DEBUG
				return((int)resultado); //Não retorna daqui seestiver debugando.
#endif
			}
		}
	}
	return (int)resultado;
}


double auto_correlation_function(int32_t *data, int32_t lag)
{
	double suma = 0;
	double resultado = 0;
	for(int i = 0; i < (BUFFER_SIZE - lag); i++){
		suma += ((data[i]) * (data[i + lag]));
	}
	resultado = suma / BUFFER_SIZE;
	return resultado;
}


int64_t sum_of_elements(int32_t *data)
{
	int64_t sum = 0;
	for(int i = 0; i < BUFFER_SIZE; i++){
		sum += data[i];
	}
	return sum;
}


double sum_of_xy_elements(int32_t *data)
{
	double sum_xy = 0;
	double time = 0;
	for(int i = 0; i < BUFFER_SIZE; i++){
		sum_xy += (data[i] * time);
		time += DELAY_AMOSTRAGEM / 1000.0;
	}
	return sum_xy;
}


double sum_of_squared_elements(int32_t *data)
{
	double sum_squared = 0;
	int time = 0;
	for(int i = 0; i < BUFFER_SIZE; i++){
		sum_squared += (data[i] * data[i]);
		time += DELAY_AMOSTRAGEM / 1000.0;
	}
	return sum_squared;
}


double somatoria_x2()
{
	float incremento = (DELAY_AMOSTRAGEM / 1000.0);
	double resultado = 0.0;
	double squared_values = 0;
	float temp = 0;


	for(int i = 0; i < BUFFER_SIZE; i++){
		squared_values = temp * temp;
		temp += incremento;
		resultado += squared_values;
	}
	return resultado;
}


double rms_value(int32_t *data)
{
	double result = 0;
	double sumatoria = 0;
	double promedio = 0;
	for(int i = 0; i <BUFFER_SIZE; i++){
		sumatoria += (data[i] * data[i]);
	}
	promedio = sumatoria / BUFFER_SIZE;
	if (promedio < 0) promedio = 0;
	result = sqrt(promedio);
	return result;
}




// PARA baseline
// Elimina la tendencia polinomial de grado dado (3 o 4 recomendado)
// Función interna para resolver un sistema lineal por eliminación de Gauss
static void solve_linear_system(float **A, float *b, float *x, int n) {
    for (int i = 0; i < n; i++) {
        // Pivoteo parcial
        float maxEl = fabsf(A[i][i]);
        int maxRow = i;
        for (int k = i + 1; k < n; k++) {
            if (fabsf(A[k][i]) > maxEl) {
                maxEl = fabsf(A[k][i]);
                maxRow = k;
            }
        }
        // Intercambio de filas
        if (maxRow != i) {
            float *tmpA = A[i]; A[i] = A[maxRow]; A[maxRow] = tmpA;
            float tmpB = b[i]; b[i] = b[maxRow]; b[maxRow] = tmpB;
        }

        // Normalización y eliminación
        for (int k = i + 1; k < n; k++) {
            float c = -A[k][i] / A[i][i];
            for (int j = i; j < n; j++)
                A[k][j] += c * A[i][j];
            b[k] += c * b[i];
        }
    }

    // Sustitución hacia atrás
    for (int i = n - 1; i >= 0; i--) {
        x[i] = b[i] / A[i][i];
        for (int k = i - 1; k >= 0; k--)
            b[k] -= A[k][i] * x[i];
    }
}

void remove_polynomial_baseline(float *data, size_t n, int degree) {
    if (degree < 1 || degree > 6 || n < (size_t)(degree + 1)) return;

    // Crear matriz A (ecuaciones normales) y vector b
    float **A = (float **)malloc((degree + 1) * sizeof(float *));
    for (int i = 0; i <= degree; i++)
        A[i] = (float *)calloc(degree + 1, sizeof(float));
    float *b = (float *)calloc(degree + 1, sizeof(float));
    float *coef = (float *)calloc(degree + 1, sizeof(float));

    // Calcular sumatorias para mínimos cuadrados
    for (size_t i = 0; i < n; i++) {
        float x = (float)i;
        float y = data[i];
        for (int row = 0; row <= degree; row++) {
            for (int col = 0; col <= degree; col++)
                A[row][col] += powf(x, row + col);
            b[row] += y * powf(x, row);
        }
    }

    // Resolver el sistema
    solve_linear_system(A, b, coef, degree + 1);

    // Aplicar corrección
    for (size_t i = 0; i < n; i++) {
        float x = (float)i;
        float y_fit = 0.0f;
        for (int j = 0; j <= degree; j++)
            y_fit += coef[j] * powf(x, j);
        data[i] -= y_fit;
    }

    for (int i = 0; i <= degree; i++) free(A[i]);
    free(A); free(b); free(coef);
}