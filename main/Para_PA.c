#include <string.h>
#include "freertos/FreeRTOS.h"
#include <freertos/task.h>
#include "freertos/event_groups.h" // Para wifi
#include "esp_timer.h"
#include "esp_wifi.h"
#include "esp_system.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "driver/gpio.h"
#include "Para_PA.h"
#include "max30102_api.h"
#include "algorithm.h"
#include "i2cdev.h"  //sustitución de i2c_api.h por i2cdev.h
#include <esp_err.h> //MPU6050
#include <esp_log.h> //MPU6050
//#include <mpu6050.h> //MPU6050
#include <stdio.h>
#include <stdint.h>
#include "esp_mac.h" // Para wifi
#include "esp_log.h"
#include "esp_netif_net_stack.h"
#include "esp_netif.h"
#include "lwip/inet.h"
#include "lwip/netdb.h"
#include "lwip/sockets.h"
#include "lwip/err.h"
#include "lwip/sys.h"
#include "esp_sleep.h"  // Para dormir el ESP32C3
#include "esp_netif_sntp.h"
#include "lwip/ip_addr.h"
#include "esp_sntp.h"

#include "esp_crt_bundle.h"
#include "esp_http_client.h"
// Para hacer ping
#include "ping/ping_sock.h"
#include "lwip/inet.h"
#include "wifi_nvs.h"

#include <math.h>
//#include "mpu6050_regs.h"

#include <sys/time.h>
//#include <esp_idf_lib_helpers.h>
//#include "ds18x20.h"
#include "rom/ets_sys.h"



#include "filter.h" //! Se añade para Presion Arterial

#define CONFIG_SDA_GPIO 8
#define CONFIG_SCL_GPIO 9
//#define DS_PIN 2

//* Constantes para envio de datos a la base de datos
#define SENSOR_MAX  0
#define MOV  1
#define TEMPERATURA  2
#define PRUEBA 3
#define SEE 4
//float saturacion;
//int hr;
//double correlacion;
//float acc_x, acc_y, acc_z;
char timestamp_str[25];
int ID = 1;

typedef struct {
    float saturacion;
    int hr;
    double correlacion;
    //float acc_x, acc_y, acc_z;
    char post[16];
    char evento[18];
    float temp_real;
    char nivel_temp[18];
} sensor_data_t;

sensor_data_t sensor_data;         // datos compartidos
SemaphoreHandle_t sensor_mutex;    // mutex global




//* Definición de manejadores de tareas
TaskHandle_t processor_handle = NULL;
TaskHandle_t sensor_reader_handle = NULL;

// Definición de variables globales
int32_t red_data = 0;
int32_t ir_data = 0;
int32_t red_data_buffer[BUFFER_SIZE];
int32_t ir_data_buffer[BUFFER_SIZE];
double auto_correlationated_data[BUFFER_SIZE];

int32_t ir_see = 0;
int32_t red_see = 0;

//* Variables para el cálculo de SpO2
#define SPO2_WINDOW_SIZE 5  // Tamaño de la ventana para el cálculo de SpO2
float spo2_buffer[SPO2_WINDOW_SIZE] = {0};
int spo2_index = 0;
float spo2_running_sum = 0;
int spo2_count = 0; // Cuenta cuántos valores han llegado al inicio
int check_value = 0; //Variable para comprobar si el valor de SpO2 es válido
int check_value_HR = 0; //Variable para comprobar si el valor de SpO2 es válido

//* Variables para el cálculo de HEART RATE
#define BPM_WINDOW_SIZE 5  // Tamaño de la ventana para el cálculo de Heart rate
float bpm_buffer[BPM_WINDOW_SIZE] = {0};
int bpm_index = 0;
float bpm_running_sum  = 0;
int bpm_count = 0; // Cuenta cuántos valores han llegado al inicio


char *data = NULL;

#define DELAY_AMOSTRAGEM 40  // Tiempo de muestreo en milisegundos
//#define DELAY_AMOSTRAGEM 10

#define DEBUG true  // Habilita el modo de depuración para imprimir datos en la consola


//*Declaración de funciones
void app_main();
void fill_buffers_data();
//void teleplot_task(void *arg);
void sensor_data_reader(void *pvParameters);
float spo2_suave(float new_spo2_value);
float heart_rate_suave(float new_bpm_value);
//void http_rest_with_url(void *p);
//void http_send_sensor_data(void *pvParameters);
void init_nvs(void);
void guardar_datos_nvs(void);
void cargar_datos_nvs(void);





static max30102_dev_t max; // Instancia del dispositivo MAX30102

bool check_sleep_MAX = true; //Para PROBAR DORMIR MAX30102




void app_main(void)
{

    // Desactivar logs para que la salida serial sea "limpia"
    esp_log_level_set("*", ESP_LOG_NONE);

    // Desactivar buffering en stdout para que printf se vea inmediatamente
    setvbuf(stdout, NULL, _IONBF, 0);


	init_nvs();


    ESP_ERROR_CHECK(i2cdev_init());
    // Cargar últimos datos desde NVS (si existen)
    sensor_mutex = xSemaphoreCreateMutex();
    if (sensor_mutex == NULL)
    {
        ESP_LOGE("APP", "Error creando mutex");
        return;
    }
    

        
    // Crear tareas sensores
    xTaskCreate(sensor_data_reader, "Data", 10240, NULL, 5, &sensor_reader_handle);
	//xTaskCreate(teleplot_task, "teleplot_task", 4096, NULL, 5, NULL);
}

/*
void teleplot_task(void *arg)
{
    filter_init();

    while (1) {

		read_max30102_fifo(&max, &red_data, &ir_data);
        float ir_raw = ir_data;  // lee del sensor
        float ir_nodc = remove_dc(ir_raw);
        float ir_filtered = filter_process(ir_nodc);

        printf(">ir:%.3f\r\n", ir_filtered);
        fflush(stdout);

        vTaskDelay(pdMS_TO_TICKS(10));  // 10 ms = 100 Hz

		
        //printf(">ir:%ld\r\n", ir_see);
        //printf(">red:%ld\r\n", red_see);
        //printf(">corr:%.3f\r\n", ax);
        //fflush(stdout);

        //printf("%ld,%ld,\r\n", ir_see, red_see);
        //fflush(stdout);

    }

}
*/

//? Funcionamiento de la detección y procesamiento de FC y SpO2

void sensor_data_reader(void *pvParameters)
{
    // Configuración inicial del MAX30102
	static max_config config = { 0 };
	// Asignar valores funcionales a los campos
    config.data2  = 0x00; // Desactiva interrupciones de temperatura
    config.data3  = 0x00; // FIFO_WR_PTR
    config.data4  = 0x00; // OVF_COUNTER
    config.data5  = 0x00; // FIFO_RD_PTR
    config.data6  = 0x0F; // FIFO_CONFIG: promedio de 4 muestras, rollover habilitado
    config.data7  = 0x03; // MODE_CONFIG: modo SpO2
    config.data8  = 0x27; // SPO2_CONFIG: 100Hz, 411us, rango 4096nA
    //config.data8  = 0x63; // SPO2_CONFIG: 50 Hz, 18 bits (411us), rango 8192 nA
	config.data9  = 0x24; // LED1 (rojo): corriente 3.6 mA aprox
    config.data10 = 0x24; // LED2 (IR): corriente 3.6 mA aprox
    config.data11 = 0x7F; // PILOT_PA
    config.data12 = 0x21; // LED slot: slot1 = RED, slot2 = IR
    config.data13 = 0x00; // Slots 3 y 4 desactivados


    ESP_ERROR_CHECK(max30102_init_desc(&max, 0x57, I2C_NUM_0, CONFIG_SDA_GPIO, CONFIG_SCL_GPIO));


	vTaskDelay(pdMS_TO_TICKS(100));
	max30102_init(&max, &config);
	init_time_array();
	uint64_t ir_mean;
	uint64_t red_mean;
	float temperature;
	double r0_autocorrelation;
    float heart_rate_filtrado = 0;
    float SpO2_filtrado = 0;

	filter_init();  //! Se añade para Presion Arterial

	for(;;){
		fill_buffers_data();                    // Rellena los buffers con datos del sensor
		temperature = get_max30102_temp(&max);      // Lee temperatura del sensor
		remove_dc_part(ir_data_buffer, red_data_buffer, &ir_mean, &red_mean);   // Elimina la componente DC de las señales
		
		//!==================================================== Cambio aqui =======
		// Convierte los datos int32_t a float para procesarlos
		float ir_buf_f[BUFFER_SIZE];
        float red_buf_f[BUFFER_SIZE];
        for (size_t i = 0; i < BUFFER_SIZE; ++i) {
            ir_buf_f[i]  = (float)ir_data_buffer[i];
            red_buf_f[i] = (float)red_data_buffer[i];
        }
		// Aplicar filtro Butterworth pasa banda
		for (size_t i = 0; i < BUFFER_SIZE; ++i)
		{
			ir_buf_f[i] = filter_process(ir_buf_f[i]);
			red_buf_f[i] = filter_process(red_buf_f[i]);
		}
		//!==================================================== Cambio aqui =======
		// Elimina la tendencia polinomial de las señales
		remove_polynomial_baseline(ir_buf_f, BUFFER_SIZE, 4);  // Elimina tendencia polinomial
		remove_polynomial_baseline(red_buf_f, BUFFER_SIZE, 4); // Elimina tendencia polinomial

		/*//!==================================================== Cambio aqui =======
		// Aplicar filtro Butterworth pasa banda
		for (size_t i = 0; i < BUFFER_SIZE; ++i)
		{
			ir_buf_f[i] = filter_process(ir_buf_f[i]);
			red_buf_f[i] = filter_process(red_buf_f[i]);
		} //!==================================================== Cambio aqui ======= 
*/
		//!==================================================== Cambio aqui =======
		// Convierte los datos float de nuevo a int32_t para el procesamiento posterior
		for (size_t i = 0; i < BUFFER_SIZE; ++i) {
            ir_data_buffer[i]  = (int32_t)roundf(ir_buf_f[i]);
            red_data_buffer[i] = (int32_t)roundf(red_buf_f[i]);
        }//!==================================================== Cambio aqui =======

		//remove_trend_line(ir_data_buffer);        // Elimina tendencia lineal
		//remove_trend_line(red_data_buffer);       // Elimina tendencia lineal	


		double pearson_correlation = correlation_datay_datax(red_data_buffer, ir_data_buffer);     // Evalúa la calidad de señal
		int heart_rate = calculate_heart_rate(ir_data_buffer, &r0_autocorrelation, auto_correlationated_data);    // Calcula la frecuencia cardíaca
        


        printf("\n");

        if (check_sleep_MAX == true){ // Para saber si el MAX30102 está dormido o despierto
            if(heart_rate <= 0 || heart_rate == 333){
				heart_rate = 333;
                //hr = heart_rate;
			}
			else{
				heart_rate_filtrado = heart_rate_suave(heart_rate);
                //hr = heart_rate_filtrado;
				printf("Heart rate filtrado = %.2f\n", heart_rate_filtrado);
			}
		printf("HEART_RATE %d\n", heart_rate);
		printf("correlacion %f\n", pearson_correlation);
		printf("Temperature %f\n", temperature);

		//correlacion = pearson_correlation;
        
		if(pearson_correlation >= 0.7){   //Las dos señales IR y RED deben estar fuertemente relacionadas.
			double spo2 = spo2_measurement(ir_data_buffer, red_data_buffer, ir_mean, red_mean);
			
			if(spo2 <= 0 || spo2 > 100){
				spo2 = 0;
				//saturacion = 0;
				printf("Valor fuera de rango, mala señal.\n");
			}
			else{
				SpO2_filtrado = spo2_suave(spo2);
				//saturacion = SpO2_filtrado;
				printf("SpO2 filtrado = %.2f\n", SpO2_filtrado);
			}

			
			printf("SPO2 %f\n", spo2);

			//! Modo DEBUG: para imprimit datos en TELEPLOT =============================================
			for (int i = 0; i < BUFFER_SIZE; i++)
			{
				printf(">ir_filtered:%ld\n", ir_data_buffer[i]);
				printf(">red_filtered:%ld\n", red_data_buffer[i]);
				fflush(stdout);
				vTaskDelay(pdMS_TO_TICKS(10)); // Pequeño retardo para no saturar
			}
			//! =========================================================================================
		}

        xSemaphoreTake(sensor_mutex, portMAX_DELAY);
        sensor_data.saturacion = SpO2_filtrado;
        sensor_data.hr = heart_rate_filtrado;
        sensor_data.correlacion = pearson_correlation;
        xSemaphoreGive(sensor_mutex);
        vTaskDelay(pdMS_TO_TICKS(2000));
        }
		

/*
		if(heart_rate <= 0 || heart_rate == 333){
				heart_rate = 333;
                //hr = heart_rate;
			}
			else{
				float heart_rate_filtrado = heart_rate_suave(heart_rate);
                hr = heart_rate_filtrado;
				printf("Heart rate filtrado = %.2f\n", heart_rate_filtrado);
			}
		printf("HEART_RATE %d\n", heart_rate);
		printf("correlacion %f\n", pearson_correlation);
		printf("Temperature %f\n", temperature);

		correlacion = pearson_correlation;

		if(pearson_correlation >= 0.7){   //Las dos señales IR y RED deben estar fuertemente relacionadas.
			double spo2 = spo2_measurement(ir_data_buffer, red_data_buffer, ir_mean, red_mean);
			
			if(spo2 <= 0 || spo2 > 100){
				spo2 = 0;
				//saturacion = 0;
				printf("Valor fuera de rango, mala señal.\n");
			}
			else{
				float SpO2_filtrado = spo2_suave(spo2);
				saturacion = SpO2_filtrado;
				printf("SpO2 filtrado = %.2f\n", SpO2_filtrado);
			}
			

			printf("SPO2 %f\n", spo2);

		} */
		printf("\n");
/*
#if DEBUG    // Con esto se puede hacer debug de los datos.
		for(int i = 0; i < BUFFER_SIZE; i++){
			printf("%ld", ir_data_buffer[i]);
			printf("  ");
			printf("%ld", red_data_buffer[i]);
			printf("  ");
			printf("%f", auto_correlationated_data[i]);
			printf("  ");
		}   printf("\n");
#endif  
*/

	}
	
}

// Rellena los buffers con datos del sensor
void fill_buffers_data()
{
	//static int64_t last_time = 0;
	for(int i = 0; i < BUFFER_SIZE; i++){

		read_max30102_fifo(&max, &red_data, &ir_data);
		ir_data_buffer[i] = ir_data;
		red_data_buffer[i] = red_data;
        ir_see = ir_data;
        red_see = red_data;
		ir_data = 0;
		red_data = 0;
		vTaskDelay(pdMS_TO_TICKS(DELAY_AMOSTRAGEM));
	}
}

//PROMEDIO SUAVE PARA SpO2
float spo2_suave(float new_spo2_value) {

	//Validación del valor de Spo2
	if (spo2_count == 0) {
		spo2_buffer[spo2_index] = new_spo2_value; // Si es el primer valor, lo guarda directamente
		spo2_running_sum = new_spo2_value; // Inicializa la suma
		spo2_index = (spo2_index + 1) % SPO2_WINDOW_SIZE; //Avanza el indice
		spo2_count = 1; // Incrementa el contador
		return new_spo2_value; // Retorna el primer valor
	}
	printf("Último valor válido: %f\n", spo2_buffer[spo2_index]); //Solo de prueba para ver el valor de Spo2 anterior
	// Compara el nuevo valor con el último valor válido
	if (((new_spo2_value)>=(spo2_buffer[spo2_index]+10) ||(new_spo2_value)<=(spo2_buffer[spo2_index]-10)) && check_value < 3){
   		check_value++;
		printf("Valor de SpO2 no válido: %f\n", new_spo2_value); //Solo de prueba para ver el valor de Spo2 no válido
	}
	else{
		check_value = 0; // Resetea el contador si el valor es válido

    	spo2_running_sum -= spo2_buffer[spo2_index];  // Quita el valor viejo
    	spo2_buffer[spo2_index] = new_spo2_value;     // Inserta el nuevo
    	spo2_running_sum += new_spo2_value;           // Suma el nuevo
    	spo2_index = (spo2_index + 1) % SPO2_WINDOW_SIZE;

    if (spo2_count < SPO2_WINDOW_SIZE) {
        spo2_count++;  // Al principio, no hay suficientes valores
    }
	}
	return spo2_running_sum / spo2_count;  // Promedio parcial o completo
}

//PROMEDIO PARA HEART RATE
float heart_rate_suave(float new_bpm_value) {


    //Validación del valor de Spo2
	if (bpm_count == 0) {
		bpm_buffer[bpm_index] = new_bpm_value; // Si es el primer valor, lo guarda directamente
		bpm_running_sum = new_bpm_value; // Inicializa la suma
		bpm_index = (bpm_index + 1) % BPM_WINDOW_SIZE; //Avanza el indice
		bpm_count = 1; // Incrementa el contador
		return new_bpm_value; // Retorna el primer valor
	}
	printf("Último valor válido: %f\n", bpm_buffer[bpm_index]); //Solo de prueba para ver el valor de Spo2 anterior
	// Compara el nuevo valor con el último valor válido
	if (((new_bpm_value)>=(bpm_buffer[bpm_index]+30) ||(new_bpm_value)<=(bpm_buffer[bpm_index]-25)) && check_value_HR < 3){
   		check_value_HR++;
		printf("Valor de HR no válido: %f\n", new_bpm_value); //Solo de prueba para ver el valor de Spo2 no válido
	}
    else
    {
        check_value_HR = 0; // Resetea el contador si el valor es válido

        bpm_running_sum -= bpm_buffer[bpm_index]; // Quita el valor viejo
        bpm_buffer[bpm_index] = new_bpm_value;    // Inserta el nuevo
        bpm_running_sum += new_bpm_value;         // Suma el nuevo
        bpm_index = (bpm_index + 1) % BPM_WINDOW_SIZE;

        if (bpm_count < BPM_WINDOW_SIZE)
        {
            bpm_count++; // Al principio, no hay suficientes valores
        }
    }

    return bpm_running_sum / bpm_count;  // Promedio parcial o completo
}








// Esta función inicializa la NVS
void init_nvs(void){
    
    // Inicializa el almacenamiento NVS (Non-Volatile Storage)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
}



// Esta función selecciona el json a enviar a la base de datos

void guardar_datos_nvs(void) {
    sensor_data_t copia;

    xSemaphoreTake(sensor_mutex, portMAX_DELAY);
    copia = sensor_data;
    xSemaphoreGive(sensor_mutex);

    nvs_handle_t nvs;
    nvs_open("storage", NVS_READWRITE, &nvs);

    nvs_set_blob(nvs, "ultimos_datos", &copia, sizeof(copia));
    nvs_commit(nvs);
    nvs_close(nvs);
}

void cargar_datos_nvs(void) {
    sensor_data_t copia;
    size_t length = sizeof(copia);

    nvs_handle_t nvs;
    nvs_open("storage", NVS_READONLY, &nvs);

    if (nvs_get_blob(nvs, "ultimos_datos", &copia, &length) == ESP_OK) {
        xSemaphoreTake(sensor_mutex, portMAX_DELAY);
        sensor_data = copia;
        xSemaphoreGive(sensor_mutex);
        ESP_LOGI("NVS", "Datos restaurados desde NVS");
    } else {
        ESP_LOGW("NVS", "No había datos guardados en NVS");
    }

    nvs_close(nvs);
}


