#include "telemetry_queue.h"

namespace {

TelemetryBatch queue[kTelemetryQueueCapacity];
size_t queueHead = 0;
size_t queueSize = 0;
uint32_t droppedCount = 0;

}  // namespace

bool enqueueTelemetryBatch(const TelemetryBatch& batch) {
  bool droppedOldest = false;
  if (queueSize == kTelemetryQueueCapacity) {
    queueHead = (queueHead + 1) % kTelemetryQueueCapacity;
    --queueSize;
    ++droppedCount;
    droppedOldest = true;
  }

  const size_t tail = (queueHead + queueSize) % kTelemetryQueueCapacity;
  queue[tail] = batch;
  ++queueSize;
  return droppedOldest;
}

bool peekTelemetryBatch(TelemetryBatch& batch) {
  if (queueSize == 0) {
    return false;
  }
  batch = queue[queueHead];
  return true;
}

void removeTelemetryBatch() {
  if (queueSize == 0) {
    return;
  }
  queueHead = (queueHead + 1) % kTelemetryQueueCapacity;
  --queueSize;
}

uint32_t getTelemetryQueueSize() {
  return static_cast<uint32_t>(queueSize);
}

uint32_t getTelemetryDroppedCount() {
  return droppedCount;
}
