#include "max30102_api.h"
#include "i2cdev.h"  //sustitución de i2c_api.h por i2cdev.h




void max30102_init(max30102_dev_t *dev, max_config *configuration)
{
    write_max30102_reg(dev, REG_INTR_ENABLE_2,  configuration->data2);
    write_max30102_reg(dev, REG_FIFO_WR_PTR,    configuration->data3);
    write_max30102_reg(dev, REG_OVF_COUNTER,    configuration->data4);
    write_max30102_reg(dev, REG_FIFO_RD_PTR,    configuration->data5);
    write_max30102_reg(dev, REG_FIFO_CONFIG,    configuration->data6);
    write_max30102_reg(dev, REG_MODE_CONFIG,    configuration->data7);
    write_max30102_reg(dev, REG_SPO2_CONFIG,    configuration->data8);
    write_max30102_reg(dev, REG_LED1_PA,        configuration->data9);
    write_max30102_reg(dev, REG_LED2_PA,        configuration->data10);
    write_max30102_reg(dev, REG_PILOT_PA,       configuration->data11);
    write_max30102_reg(dev, REG_MULTI_LED_CTRL1, configuration->data12);
    write_max30102_reg(dev, REG_MULTI_LED_CTRL2, configuration->data13);
}

esp_err_t max30102_init_desc(max30102_dev_t *dev, uint8_t addr, i2c_port_t port, gpio_num_t sda, gpio_num_t scl)
{
    dev->i2c_dev.port = port;
    dev->i2c_dev.addr = addr;
    dev->i2c_dev.cfg.sda_io_num = sda;
    dev->i2c_dev.cfg.scl_io_num = scl;
    dev->i2c_dev.cfg.sda_pullup_en = GPIO_PULLUP_ENABLE;
    dev->i2c_dev.cfg.scl_pullup_en = GPIO_PULLUP_ENABLE;
    dev->i2c_dev.cfg.master.clk_speed = 100000;

    return i2c_dev_create_mutex(&dev->i2c_dev);  // Optional: Mutex para thread-safe
}


void read_max30102_fifo(max30102_dev_t *dev, int32_t *red, int32_t *ir) //modificada
{
    uint8_t data[6];
    uint8_t reg = REG_FIFO_DATA;

    i2c_dev_write(&dev->i2c_dev, NULL, 0, &reg, 1);
    i2c_dev_read(&dev->i2c_dev, NULL, 0, data, 6);

    *red = ((int32_t)data[0] << 16) | (data[1] << 8) | data[2];
    *ir  = ((int32_t)data[3] << 16) | (data[4] << 8) | data[5];
}


void read_max30102_reg(max30102_dev_t *dev, uint8_t reg, uint8_t *data, size_t len)  //modificada
{
    i2c_dev_write(&dev->i2c_dev, NULL, 0, &reg, 1);
    i2c_dev_read(&dev->i2c_dev, NULL, 0, data, len);
}


void write_max30102_reg(max30102_dev_t *dev, uint8_t reg, uint8_t val)  //modificada
{
    uint8_t data[2] = { reg, val };
    i2c_dev_write(&dev->i2c_dev, NULL, 0, data, 2);
}
/*

esp_err_t write_max30102_reg(max30102_dev_t *dev, uint8_t reg, uint8_t data)
{
    return i2c_dev_write_reg(dev, reg, &data, 1);
}
*/

float get_max30102_temp(max30102_dev_t *dev)   //modificada
{
    uint8_t int_temp, frac_temp;
    write_max30102_reg(dev, REG_TEMP_CONFIG, 0x01);
    read_max30102_reg(dev, REG_TEMP_INTR, &int_temp, 1);
    read_max30102_reg(dev, REG_TEMP_FRAC, &frac_temp, 1);
    return int_temp + (frac_temp / 10.0);
}

///////* Para probar una función de shutdown *//////

void max30102_shutdown(max30102_dev_t *dev)
{
    max_config cfg; // Crea una instancia de max_config para almacenar la configuración actual

    // Leer 1 byte del registro 0x09 (MODE_CONFIG) en cfg.data7
    read_max30102_reg(dev, REG_MODE_CONFIG, &cfg.data7, 1); // Lee el registro de modo actual

    //Modificar SOLO el bit SHDN del “byte” leido
    // Activar shutdown
    cfg.MODE_CONF.SHDN = 1; // Pone el bit SHDN a 1 para dormir

    // Escribir el byte completo de vuelta al registro 0x09
    write_max30102_reg(dev, REG_MODE_CONFIG, cfg.data7); // Escribe el registro modificado de vuelta al dispositivo
}

void max30102_wakeup(max30102_dev_t *dev)
{
    max_config cfg;

    // Leer el registro 0x09 en cfg.data7
    read_max30102_reg(dev, REG_MODE_CONFIG, &cfg.data7, 1);

    // Desactivar shutdown
    cfg.MODE_CONF.SHDN = 0;

    // Escribir el registro de nuevo
    write_max30102_reg(dev, REG_MODE_CONFIG, cfg.data7);
}
