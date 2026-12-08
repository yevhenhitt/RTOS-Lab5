
#include <stdio.h>
#include <stdint.h>

#include "FreeRTOS.h"
#include "task.h"
#include "timers.h"

#define VARIANT 5
#define EXPERIMENT 1

#define TIMEOUT_MS 2000
#define STOP_AFTER_PACKETS 10

#define ERROR_PACKET_LOSS (1UL << 0)
#define ERROR_NO_DATA     (1UL << 1)

#if EXPERIMENT == 1

#define GENERATOR_PERIOD_MS 500
#define CONSUMER_WORK_MS 200

#elif EXPERIMENT == 2

#define GENERATOR_PERIOD_MS 100
#define CONSUMER_WORK_MS 500

#elif EXPERIMENT == 3

#define GENERATOR_PERIOD_MS 500
#define CONSUMER_WORK_MS 200

#else
#error Invalid experiment number
#endif

static TaskHandle_t xGeneratorTask = NULL;
static TaskHandle_t xConsumerTask = NULL;
static TaskHandle_t xErrorTask = NULL;

static TimerHandle_t xPeriodicTimer = NULL;
static TimerHandle_t xTimeoutTimer = NULL;

static uint32_t generatedPackets = 0;
static uint32_t processedPackets = 0;
static uint32_t lostPackets = 0;

/* ==========================================
   Periodic timer callback
   ========================================== */

static void vPeriodicCallback(TimerHandle_t xTimer)
{
    (void)xTimer;

    xTaskNotifyGive(xGeneratorTask);
}

/* ==========================================
   One-shot timer callback
   ========================================== */

static void vTimeoutCallback(TimerHandle_t xTimer)
{
    (void)xTimer;

    xTaskNotify(
        xErrorTask,
        ERROR_NO_DATA,
        eSetBits
    );
}

/* ==========================================
   Generator task
   ========================================== */

static void vGenerator(void* arg)
{
    (void)arg;

    for (;;)
    {
        ulTaskNotifyTake(pdFALSE, portMAX_DELAY);

        generatedPackets++;

        taskENTER_CRITICAL();

        printf(
            "[Generator] Packet #%u generated | Tick: %llu\n",
            (unsigned int)generatedPackets,
            (unsigned long long)xTaskGetTickCount()
        );

        taskEXIT_CRITICAL();

        xTaskNotifyGive(xConsumerTask);

#if EXPERIMENT == 3

        if (generatedPackets >= STOP_AFTER_PACKETS)
        {
            BaseType_t result = xTimerStop(
                xPeriodicTimer,
                portMAX_DELAY
            );

            configASSERT(result == pdPASS);

            taskENTER_CRITICAL();

            printf(
                "\n[Generator] Generation stopped | Tick: %llu\n\n",
                (unsigned long long)xTaskGetTickCount()
            );

            taskEXIT_CRITICAL();

            vTaskSuspend(NULL);
        }

#endif
    }
}

/* ==========================================
   Consumer task
   ========================================== */

static void vConsumer(void* arg)
{
    (void)arg;

    for (;;)
    {
        uint32_t received = ulTaskNotifyTake(
            pdTRUE,
            portMAX_DELAY
        );

        if (received > 0)
        {
            /* Restart the inactivity timer. */
            BaseType_t result = xTimerReset(
                xTimeoutTimer,
                portMAX_DELAY
            );

            configASSERT(result == pdPASS);

            uint32_t lost = received - 1;

            processedPackets++;
            lostPackets += lost;

            taskENTER_CRITICAL();

            printf(
                "[Consumer] Received: %u | "
                "Processed: %u | Lost: %u | Tick: %llu\n",
                (unsigned int)received,
                (unsigned int)processedPackets,
                (unsigned int)lostPackets,
                (unsigned long long)xTaskGetTickCount()
            );

            taskEXIT_CRITICAL();

            if (lost > 0)
            {
                taskENTER_CRITICAL();

                printf(
                    "[Consumer] Dropped %u accumulated packets\n",
                    (unsigned int)lost
                );

                taskEXIT_CRITICAL();

                xTaskNotify(
                    xErrorTask,
                    ERROR_PACKET_LOSS,
                    eSetBits
                );
            }

            /* Simulate packet processing. */
            vTaskDelay(
                pdMS_TO_TICKS(CONSUMER_WORK_MS)
            );
        }
    }
}

/* ==========================================
   Error task
   ========================================== */

static void vError(void* arg)
{
    (void)arg;

    uint32_t events;

    for (;;)
    {
        if (xTaskNotifyWait(
            0,
            UINT32_MAX,
            &events,
            portMAX_DELAY) == pdTRUE)
        {
            taskENTER_CRITICAL();

            if (events & ERROR_PACKET_LOSS)
            {
                printf(
                    "[Error] PACKET LOSS | Total lost: %u | Tick: %llu\n",
                    (unsigned int)lostPackets,
                    (unsigned long long)xTaskGetTickCount()
                );
            }

            if (events & ERROR_NO_DATA)
            {
                printf(
                    "[Error] NO DATA TIMEOUT | "
                    "Timeout: %d ms | Tick: %llu\n",
                    TIMEOUT_MS,
                    (unsigned long long)xTaskGetTickCount()
                );
            }

            taskEXIT_CRITICAL();
        }
    }
}

/* ==========================================
   Laboratory entry point
   ========================================== */

void lab5_start(void)
{
    BaseType_t result;

    printf("RTOS Laboratory Work 5\n");
    printf("Variant: %d\n", VARIANT);
    printf("Experiment: %d\n", EXPERIMENT);

    printf(
        "Generator period: %d ms\n",
        GENERATOR_PERIOD_MS
    );

    printf(
        "Consumer processing time: %d ms\n",
        CONSUMER_WORK_MS
    );

    printf("Inactivity timeout: %d ms\n", TIMEOUT_MS);

#if EXPERIMENT == 3
    printf("Stop after: %d packets\n", STOP_AFTER_PACKETS);
#endif

    printf("\n");

    /* Create tasks. */

    result = xTaskCreate(
        vGenerator,
        "GeneratorTask",
        1024,
        NULL,
        2,
        &xGeneratorTask
    );

    configASSERT(result == pdPASS);

    result = xTaskCreate(
        vConsumer,
        "ConsumerTask",
        1024,
        NULL,
        1,
        &xConsumerTask
    );

    configASSERT(result == pdPASS);

    result = xTaskCreate(
        vError,
        "ErrorTask",
        1024,
        NULL,
        3,
        &xErrorTask
    );

    configASSERT(result == pdPASS);

    /* Create periodic timer. */

    xPeriodicTimer = xTimerCreate(
        "PacketTimer",
        pdMS_TO_TICKS(GENERATOR_PERIOD_MS),
        pdTRUE,
        NULL,
        vPeriodicCallback
    );

    configASSERT(xPeriodicTimer != NULL);

    /* Create one-shot timer. */

    xTimeoutTimer = xTimerCreate(
        "TimeoutTimer",
        pdMS_TO_TICKS(TIMEOUT_MS),
        pdFALSE,
        NULL,
        vTimeoutCallback
    );

    configASSERT(xTimeoutTimer != NULL);

    /* Start timers. */

    result = xTimerStart(xPeriodicTimer, 0);
    configASSERT(result == pdPASS);

    result = xTimerStart(xTimeoutTimer, 0);
    configASSERT(result == pdPASS);

    vTaskStartScheduler();
}
