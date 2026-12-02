/************************************************************************************************
 * @file   main.c
 *
 * @brief  Main file for fw_102_103
 *
 * @date   2025-08-23
 * @author Midnight Sun Team #24 - MSXVI
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "ads1115.h"
#include "delay.h"
#include "gpio.h"
#include "log.h"
#include "mcu.h"
#include "queues.h"

/* Intra-component Headers */
#include "fw_102_103.h"

/* TODO: FW103 Add reader task period. Feel free to play around with these values! */
#define BLINKY_PERIOD_MS 1000U
#define ADS1115_SAMPLING_PERIOD_MS 1000U

static GpioAddress blinky_gpio = {
  /* --------------------- FW102 START --------------------- */
  .port = GPIO_PORT_B,
  .pin = 3,
  /* --------------------- FW102 END --------------------- */
};
/*settings start :)*/
static I2CSettings i2c_settings = {
  .scl = { .port = GPIO_PORT_B, .pin = 7U },
  .sda = { .port = GPIO_PORT_B, .pin = 6U },
  .speed = I2C_SPEED_STANDARD,
};

static GpioAddress ready_pin = {
  .port = GPIO_PORT_B,
  .pin = 0U,
};

static ADS1115_Config ads1115_cfg = {
  .i2c_addr = ADS1115_ADDR_GND,
  .i2c_port = ADS1115_I2C_PORT,
  .ready_pin = &ready_pin,
};
/*settings end :)*/

/*define length*/
#define ADS1115_QUEUE_LENGTH 10U

static uint8_t ads1115_queue_buf[ADS1115_QUEUE_LENGTH * sizeof(float)];

static Queue ads1115_data_queue = {
  /* --------------------- FW103 START --------------------- */
  .num_items = ADS1115_QUEUE_LENGTH,
  .item_size = sizeof(float),
  .storage_buf = ads1115_queue_buf,
  /* Hint: You will need to define an array to be used as the storage */
  /* --------------------- FW103 START --------------------- */
};

TASK(blinky, TASK_STACK_256) {
  /* --------------------- FW103 START --------------------- */
  while (true) {
    gpio_toggle_state(&blinky_gpio);
    LOG_DEBUG("%s: LED %s\n", blinky->name, (gpio_get_state(&blinky_gpio) == GPIO_STATE_HIGH) ? "ON" : "OFF");
    delay_ms(BLINKY_PERIOD_MS);
  }
  /* This task will blinky an LED and log the state of the pin */
  /* --------------------- FW103 END --------------------- */
}

TASK(ads1115_writer, TASK_STACK_256) {
  /* --------------------- FW103 START --------------------- */
  float voltage = 0.0f; /*store reading*/
  while (true) {
    ads1115_read_converted(&ads1115_cfg, ADS1115_CHANNEL_0, &voltage);
    if (queue_send(&ads1115_data_queue, &voltage, 0) != STATUS_CODE_OK) {
      LOG_DEBUG("%s: failed to push to queue\n", ads1115_writer->name);
    }
    delay_ms(ADS1115_SAMPLING_PERIOD_MS);
  }
  /* This task will read from the ADS1115 external chip and push its data to a queue */
  /* --------------------- FW103 END --------------------- */
}

TASK(ads1115_reader, TASK_STACK_256) {
  /* --------------------- FW103 START --------------------- */
  float newvoltage = 0.0f;
  while (true) {
    /* calls this: StatusCode queue_receive(Queue *queue, void *buf, uint32_t delay_ms);*/
    if (queue_receive(&ads1115_data_queue, &newvoltage, 2000) == STATUS_CODE_OK) {
      LOG_DEBUG("%s: got %.3f V\n", ads1115_reader->name, (double)newvoltage);
    } else {
      LOG_DEBUG("%s: nothing in queue\n", ads1115_reader->name);
    }
  }
  /* This task will read from the queue containing ADS1115 data and process it */
  /* --------------------- FW103 END --------------------- */
}

#if defined(MS_PLATFORM_X86)
TASK(ads1115_data_simulator, TASK_STACK_256) {
  /* This task simulates the I2C data for simulated off-target testing */

  unsigned int noise_rand_seed = 0xDEADBEEF;
  uint16_t simulated_voltage = 22400; /* 1.4V */

  uint16_t dummy_cfg_reg_data = 0x123;

  while (true) {
    /* Simulate noise +- 500 */
    int16_t noise = (rand_r(&noise_rand_seed) % 1001) - 500;
    uint16_t noisy_voltage = simulated_voltage + noise;

    i2c_set_rx_data(ADS1115_I2C_PORT, (uint8_t *)&dummy_cfg_reg_data, sizeof(dummy_cfg_reg_data));
    i2c_set_rx_data(ADS1115_I2C_PORT, (uint8_t *)&noisy_voltage, sizeof(noisy_voltage));
    delay_ms(ADS1115_SAMPLING_PERIOD_MS);
  }
}
#endif

int main() {
  /* --------------------- FW102 START --------------------- */
  /* Initialize the MCU, I2C, ADS1115 and blinky GPIO */
  mcu_init();
  gpio_init_pin(&blinky_gpio, GPIO_OUTPUT_PUSH_PULL, GPIO_STATE_LOW);
  i2c_init(ADS1115_I2C_PORT, &i2c_settings);
  ads1115_init(&ads1115_cfg, ADS1115_ADDR_GND, &ready_pin);
  /* --------------------- FW102 END --------------------- */

  /* Initialize printing module */
  log_init();

  /* Initialize RTOS tasks */
  tasks_init();

  /* --------------------- FW103 START --------------------- */
  queue_init(&ads1115_data_queue);
  tasks_init_task(blinky, TASK_PRIORITY(1), NULL);
  tasks_init_task(ads1115_writer, TASK_PRIORITY(2), NULL);
  tasks_init_task(ads1115_reader, TASK_PRIORITY(3), NULL);

  /* Initialize the RTOS tasks and data queue */
  /* --------------------- FW103 END --------------------- */

#if defined(MS_PLATFORM_X86)
  tasks_init_task(ads1115_data_simulator, TASK_PRIORITY(4U), NULL);
#endif

  /* Start RTOS scheduler */
  tasks_start();

  LOG_DEBUG("exiting main?");
  return 0;
}
