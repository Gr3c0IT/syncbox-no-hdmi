"""Password chosen by the owner on /aggiorna, for every kind of update and for the fallback network.

A component of its own because it must run before the safe mode check, which skips hdmi_syncbox.
"""

import esphome.codegen as cg
from esphome.components.esphome.ota import ESPHomeOTAComponent
import esphome.config_validation as cv
from esphome.const import CONF_OTA, CONF_PLATFORM
from esphome.core import CoroPriority, coroutine_with_priority
import esphome.final_validate as fv

DEPENDENCIES = ["libretiny", "wifi", "ota"]

CONF_OTA_ID = "ota_id"
AccessPassword = cg.esphome_ns.namespace("syncbox_password").class_("AccessPassword")

CONFIG_SCHEMA = cv.Schema({cv.GenerateID(CONF_OTA_ID): cv.use_id(ESPHomeOTAComponent)})


def _remove_open_upload(config):
    """captive_portal loads a POST /update without any password, active on the fallback network, also in safe mode."""
    full = fv.full_config.get()
    full[CONF_OTA] = [ota for ota in full[CONF_OTA] if ota[CONF_PLATFORM] != "web_server"]
    fv.full_config.set(full)
    return config


FINAL_VALIDATE_SCHEMA = _remove_open_upload


# After Wi-Fi and OTA, before safe_mode.
@coroutine_with_priority(CoroPriority.WEB_SERVER_OTA)
async def to_code(config):
    ota = await cg.get_variable(config[CONF_OTA_ID])
    cg.add(cg.RawExpression(f"syncbox_password::AccessPassword::begin({ota})"))
