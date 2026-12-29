#pragma once

#ifdef USE_BK72XX

#include "esphome/components/web_server_base/web_server_base.h"

namespace esphome::hdmi_syncbox {

class SyncBox;

// Zone map editor and API. Runs in the web server task; changes are deferred to the main loop.
//   GET  /              home page, uses the web_server REST and event API
//   GET  /mappa         editor page
//   GET  /map.json      {"rev","zones","default","points":[[x,y]..],"anchors":[[zone,pos]..]}
//   GET  /map/rev       revision only
//   POST /map           a=zone:pos,...   save
//   POST /map/default   forget the saved map
//   POST /map/test      c=RRGGBB...      show these colors, one per zone; empty = stop
class MapServer : public AsyncWebHandler {
 public:
  explicit MapServer(SyncBox *box) : box_(box) {}
  bool canHandle(AsyncWebServerRequest *request) const override;
  void handleRequest(AsyncWebServerRequest *request) override;
  // Form bodies must be parsed.
  bool isRequestHandlerTrivial() const override { return false; }

 protected:
  void send_map_(AsyncWebServerRequest *request);
  SyncBox *box_;
};

}  // namespace esphome::hdmi_syncbox

#endif  // USE_BK72XX
