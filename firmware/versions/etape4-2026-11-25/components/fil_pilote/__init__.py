import gzip
from pathlib import Path

import esphome.codegen as cg
from esphome.components import i2c, web_server_base
from esphome.components.web_server_base import CONF_WEB_SERVER_BASE_ID
import esphome.config_validation as cv
from esphome.const import CONF_ID

DEPENDENCIES = ["i2c", "web_server"]
AUTO_LOAD = ["select", "web_server_base"]

CONF_FIL_PILOTE_ID = "fil_pilote_id"
CONF_PAGE_ID = "page_id"

fil_pilote_ns = cg.esphome_ns.namespace("fil_pilote")
FilPilote = fil_pilote_ns.class_("FilPilote", cg.Component, i2c.I2CDevice)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(FilPilote),
            cv.GenerateID(CONF_PAGE_ID): cv.declare_id(cg.uint8),
            cv.GenerateID(CONF_WEB_SERVER_BASE_ID): cv.use_id(
                web_server_base.WebServerBase
            ),
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(i2c.i2c_device_schema(0x20))
)


async def to_code(config):
    base = await cg.get_variable(config[CONF_WEB_SERVER_BASE_ID])
    # La page est compressee puis placee dans le programme.
    page = gzip.compress((Path(__file__).parent / "page.html").read_bytes(), mtime=0)
    tableau = cg.progmem_array(config[CONF_PAGE_ID], list(page))
    var = cg.new_Pvariable(config[CONF_ID], base, tableau, len(page))
    await cg.register_component(var, config)
    await i2c.register_i2c_device(var, config)
