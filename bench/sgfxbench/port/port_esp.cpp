// ESP-IDF: CoreP4X, CoreS3 and CYD

#include <esp_cpu.h>
#include <esp_heap_caps.h>
#include <esp_memory_utils.h>
#include <esp_partition.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <sdkconfig.h>

#include <cstdio>

#include "port.hpp"

namespace port {

namespace {

// The arena is static where the heap in internal RAM is in pieces by the time
// the panel is up. As large as leaves room for the meshes: the finest grid
// fits with flat shading, on the ESP32-P4 with Gouraud shading as well.
#if CONFIG_IDF_TARGET_ESP32P4
#define STATIC_ARENA_KB 183
#elif CONFIG_IDF_TARGET_ESP32S3
#define STATIC_ARENA_KB 147
#endif
#ifdef STATIC_ARENA_KB
alignas(64) uint8_t g_arena[STATIC_ARENA_KB * 1024];
#endif

TaskHandle_t g_main = nullptr, g_worker = nullptr;
void (*volatile g_job)(int core) = nullptr;

void workerTask(void *) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    g_job(1);
    xTaskNotifyGive(g_main);
  }
}

void *allocCaps(size_t bytes, uint32_t caps) { return heap_caps_aligned_alloc(64, bytes, caps | MALLOC_CAP_8BIT); }

}  // namespace

void init() {
  g_main = xTaskGetCurrentTaskHandle();  // (on core 0)
  if (xTaskCreatePinnedToCore(workerTask, "bench1", 8192, nullptr, 5, &g_worker, 1) != pdPASS) {
    std::printf("port: no task on core 1\n");
    g_worker = nullptr;
  }
}

const char *chipName() {
#if CONFIG_IDF_TARGET_ESP32P4
  return "ESP32-P4";
#elif CONFIG_IDF_TARGET_ESP32S3
  return "ESP32-S3";
#else
  return "ESP32";
#endif
}

uint32_t cpuHz() {
  const int64_t t0 = esp_timer_get_time();
  const uint32_t c0 = esp_cpu_get_cycle_count();
  int64_t t;
  while ((t = esp_timer_get_time()) - t0 < 20000) {
  }
  const uint32_t c = esp_cpu_get_cycle_count() - c0;
  return (uint32_t)((uint64_t)c * 1000000u / (uint64_t)(t - t0));
}

uint64_t nowUs() { return (uint64_t)esp_timer_get_time(); }

int cores() { return g_worker ? 2 : 1; }

void onAllCores(void (*fn)(int core)) {
  if (!g_worker) {
    fn(0);
    return;
  }
  g_job = fn;
  xTaskNotifyGive(g_worker);
  fn(0);
  ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
}

void *allocSram(size_t bytes) { return allocCaps(bytes, MALLOC_CAP_INTERNAL); }

void *sramArena(size_t bytes) {
#ifdef STATIC_ARENA_KB
  return bytes <= sizeof(g_arena) && esp_ptr_internal(g_arena) ? g_arena : nullptr;
#else
  return allocSram(bytes);
#endif
}

void freeSram(void *p) {
#ifdef STATIC_ARENA_KB
  if (p == g_arena) return;
#endif
  heap_caps_free(p);
}

#if CONFIG_SPIRAM
bool hasPsram() { return true; }
void *allocPsram(size_t bytes) { return allocCaps(bytes, MALLOC_CAP_SPIRAM); }
#else
bool hasPsram() { return false; }
void *allocPsram(size_t) { return nullptr; }
#endif

// A partition of its own (partitions.csv) mapped into the address space, not a
// constant of the program: with CONFIG_SPIRAM_XIP_FROM_PSRAM (the CoreP4X)
// those are copied to PSRAM at the start and read from there.
const uint16_t *flashTexture() {
  constexpr size_t BYTES = 512 * 512 * 2;
  const esp_partition_t *part =
      esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "texture");
  const void *p = nullptr;
  esp_partition_mmap_handle_t handle;
  if (!part || part->size < BYTES ||
      esp_partition_mmap(part, 0, BYTES, ESP_PARTITION_MMAP_DATA, &p, &handle) != ESP_OK) {
    std::printf("port: no partition \"texture\"\n");
    return nullptr;
  }
  if (*(const uint8_t *)p == 0xFF) std::printf("port: the partition \"texture\" is empty\n");
  return (const uint16_t *)p;
}

void settle() { vTaskDelay(pdMS_TO_TICKS(20)); }

}  // namespace port
