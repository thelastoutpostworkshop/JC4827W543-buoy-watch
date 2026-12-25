#include "Extras.h"
#include <JPEGDEC.h>
#include <new>

#ifdef ARDUINO
#include <Arduino.h>
#include <WiFi.h>

bool fetchFile(const char *url, char *buffer, int capacity, int &bytes);
#endif

namespace extras {
namespace {
void *allocate(size_t bytes) {
#ifdef ARDUINO
  return ps_malloc(bytes);
#else
  return malloc(bytes);
#endif
}

// Map JPEGDEC tiles directly to the panorama. No full-size JPEG framebuffer
// is needed. The screen can read 480 consecutive pixels per row at any pan.
struct Panorama {
  uint16_t *pixels;
  int sourceW, sourceH, drawW, drawH, stride, xPad, yPad;
};

int drawTile(JPEGDRAW *tile) {
  auto &p = *static_cast<Panorama *>(tile->pUser);
  const int x0 = tile->x, y0 = tile->y;
  const int x1 = x0 + tile->iWidthUsed, y1 = y0 + tile->iHeight;
  if (x0 < 0 || y0 < 0 || x1 > p.sourceW || y1 > p.sourceH ||
      tile->iWidthUsed > tile->iWidth) return 0;
  const int firstX = (x0 * p.drawW + p.sourceW - 1) / p.sourceW;
  const int firstY = (y0 * p.drawH + p.sourceH - 1) / p.sourceH;
  const int endX = (x1 * p.drawW + p.sourceW - 1) / p.sourceW;
  const int endY = (y1 * p.drawH + p.sourceH - 1) / p.sourceH;
  for (int y = firstY; y < endY; ++y) {
    const auto *src = tile->pPixels + (y * p.sourceH / p.drawH - y0) * tile->iWidth;
    auto *dst = p.pixels + (y + p.yPad) * p.stride + p.xPad;
    for (int x = firstX; x < endX; ++x)
      dst[x] = src[x * p.sourceW / p.drawW - x0];
  }
  return 1;
}

Status render(JPEGDEC &jpeg, int bytes, Result &out) {
  const int w = jpeg.getWidth(), h = jpeg.getHeight();
  // NOAA returns HTTP 200 and a JPEG notice for both a missing camera and
  // a photo older than 16 hours. Don't reject real 2000x330 panoramas.
  if (w == 2000 && h == 330 && (bytes == 12979 || bytes == 14392))
    return Status::Unavailable;
  if (jpeg.getJPEGType() != JPEG_MODE_BASELINE || w < 1 || h < 1 ||
      w > 8192 || h > 2048) return Status::Error;

  int drawW = (192 * w + h / 2) / h, drawH = 192;
  if (drawW > 1920) {
    drawW = 1920;
    drawH = (1920 * h + w / 2) / w;
  }
  if (drawW < 1 || drawH < 1) return Status::Error;
  const int stride = drawW < 480 ? 480 : drawW;
  const size_t size = stride * 192 * sizeof(uint16_t);
  auto *pixels = static_cast<uint16_t *>(allocate(size));
  if (!pixels) return Status::Error;
  memset(pixels, 0, size);
  Panorama pan{pixels, w, h, drawW, drawH, stride, (stride - drawW) / 2, (192 - drawH) / 2};
  jpeg.setUserPointer(&pan);
  jpeg.setPixelType(RGB565_LITTLE_ENDIAN);
  if (!jpeg.decode(0, 0, 0)) {
    free(pixels);
    return Status::Error;
  }
  out.pixels = pixels;
  out.width = stride;
  out.height = 192;
  return Status::Ready;
}
}  // namespace

Status decodeCamera(uint8_t *data, int bytes, Result &out) {
  if (!data || bytes < 4 || data[0] != 0xff || data[1] != 0xd8)
    return Status::Unavailable;
  // Keep the decoder's large private buffers off the network task stack.
  void *memory = allocate(sizeof(JPEGDEC));
  if (!memory) return Status::Error;
  auto *jpeg = new (memory) JPEGDEC;
  Status status = Status::Error;
  if (jpeg->openRAM(data, bytes, drawTile)) {
    status = render(*jpeg, bytes, out);
    jpeg->close();
  }
  jpeg->~JPEGDEC();
  free(memory);
  return status;
}

#ifdef ARDUINO
namespace {
struct Request {
  char id[12];
  bool camera;
  uint32_t sequence;
};
struct Reply {
  uint32_t sequence;
  Result *data;
};
QueueHandle_t requests, replies;
Request latest{};  // Main loop only
bool immediateError;

Status load(Result &out) {
  if (WiFi.status() != WL_CONNECTED) return Status::Error;
  char url[112];
  snprintf(url, sizeof(url), out.camera
      ? "https://www.ndbc.noaa.gov/buoycam.php?station=%s"
      : "https://www.ndbc.noaa.gov/data/realtime2/%s.txt", out.id);
  // NOAA serves up to 45 days of station readings in a single text file.
  const int capacity = out.camera ? 768 * 1024 : 1536 * 1024;
  auto *buffer = static_cast<char *>(allocate(capacity));
  if (!buffer) return Status::Error;
  int bytes = 0;
  Status status = Status::Error;
  if (fetchFile(url, buffer, capacity, bytes) && bytes > 0 && bytes < capacity) {
    buffer[bytes] = 0;
    if (out.camera) {
      status = decodeCamera(reinterpret_cast<uint8_t *>(buffer), bytes, out);
    } else {
      status = parseHistory(buffer, time(nullptr), out.history)
                   ? Status::Ready : Status::Unavailable;
    }
  } else if (bytes == -404) {
    status = Status::Unavailable;
  }
  free(buffer);
  return status;
}

void discard(Result *result) {
  if (result) {
    free(result->pixels);
    free(result);
  }
}
}  // namespace

void begin() {
  if (!requests) requests = xQueueCreate(1, sizeof(Request));
  if (!replies) replies = xQueueCreate(1, sizeof(Reply));
}

void request(const char *id, bool camera) {
  ++latest.sequence;
  latest.camera = camera;
  latest.id[0] = 0;
  immediateError = true;
  if (!id || !*id || strlen(id) >= sizeof(latest.id)) return;
  strcpy(latest.id, id);
  buoy::detail::normalize(latest.id);
  for (const char *p = latest.id; *p; ++p)
    if (!(*p >= '0' && *p <= '9') && !(*p >= 'A' && *p <= 'Z')) return;
  if (requests && replies && xQueueOverwrite(requests, &latest) == pdTRUE)
    immediateError = false;
}

void service() {
  Request req;
  if (!requests || !replies || xQueueReceive(requests, &req, 0) != pdTRUE) return;
  // At most one pending request, one in-flight response and one unread reply.
  auto *memory = allocate(sizeof(Result));
  Reply response{req.sequence, memory ? new (memory) Result{} : nullptr};
  if (response.data) {
    strcpy(response.data->id, req.id);
    response.data->camera = req.camera;
    response.data->status = load(*response.data);
  }
  Reply previous;
  if (xQueueReceive(replies, &previous, 0) == pdTRUE) discard(previous.data);
  if (xQueueSend(replies, &response, 0) != pdTRUE) discard(response.data);
}

bool read(Result &out) {
  Reply reply{};
  if (!immediateError) {
    if (!replies || xQueueReceive(replies, &reply, 0) != pdTRUE) return false;
    if (reply.sequence != latest.sequence) {
      discard(reply.data);
      return false;
    }
  }
  immediateError = false;
  free(out.pixels);
  if (reply.data) {
    out = *reply.data;
    free(reply.data);  // The caller now owns pixels.
  } else {
    memset(&out, 0, sizeof(out));
    strcpy(out.id, latest.id);
    out.camera = latest.camera;
    out.status = Status::Error;
  }
  return true;
}
#endif
}  // namespace extras
