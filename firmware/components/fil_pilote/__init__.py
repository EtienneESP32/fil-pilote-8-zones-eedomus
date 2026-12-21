import gzip
from pathlib import Path
import re

import esphome.codegen as cg
from esphome.components import i2c, socket, web_server_base
from esphome.components.web_server_base import CONF_WEB_SERVER_BASE_ID
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_PORT

DEPENDENCIES = ["i2c", "web_server"]
AUTO_LOAD = ["select", "socket", "web_server_base"]

CONF_FIL_PILOTE_ID = "fil_pilote_id"
CONF_PAGE_ID = "page_id"
CONF_PAGE_TECH_ID = "page_tech_id"
CONF_EEDOMUS = "eedomus"
CONF_ADRESSE = "adresse"
CONF_API_USER = "api_user"
CONF_API_SECRET = "api_secret"
CONF_PERIPH_ZONES = "periph_zones"

fil_pilote_ns = cg.esphome_ns.namespace("fil_pilote")
FilPilote = fil_pilote_ns.class_("FilPilote", cg.Component, i2c.I2CDevice)



def _identifiant(value):
    # Place tel quel dans une adresse HTTP. Le message ne repete pas la valeur : elle est privee.
    if not isinstance(value, (str, int)) or not re.fullmatch(
        r"[A-Za-z0-9_-]{1,64}", str(value)
    ):
        raise cv.Invalid("lettres, chiffres, - et _ seulement (64 au plus)")
    return str(value)


EEDOMUS_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.Required(CONF_ADRESSE): cv.ipv4address,
            cv.Optional(CONF_PORT, default=80): cv.port,
            cv.Required(CONF_API_USER): cv.sensitive(_identifiant),
            cv.Required(CONF_API_SECRET): cv.sensitive(_identifiant),
            # Code API du peripherique de chaque zone, 0 = zone non reliee.
            cv.Required(CONF_PERIPH_ZONES): cv.All(
                [cv.int_range(min=0, max=0xFFFFFFFF)], cv.Length(min=8, max=8)
            ),
        }
    ),
    socket.consume_sockets(1, "fil_pilote"),
)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(FilPilote),
            cv.GenerateID(CONF_PAGE_ID): cv.declare_id(cg.uint8),
            cv.GenerateID(CONF_PAGE_TECH_ID): cv.declare_id(cg.uint8),
            cv.GenerateID(CONF_WEB_SERVER_BASE_ID): cv.use_id(
                web_server_base.WebServerBase
            ),
            cv.Optional(CONF_EEDOMUS): EEDOMUS_SCHEMA,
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
    # Page technique : bandeau (retour, liens eedomus) au-dessus de la page ESPHome.
    tech = gzip.compress(
        (Path(__file__).parent / "page-technique.html").read_bytes(), mtime=0
    )
    tableau_tech = cg.progmem_array(config[CONF_PAGE_TECH_ID], list(tech))
    cg.add(var.set_page_technique(tableau_tech, len(tech)))
    if eed := config.get(CONF_EEDOMUS):
        lien = var.eedomus()
        cg.add(
            lien.configurer(
                str(eed[CONF_ADRESSE]),
                eed[CONF_PORT],
                eed[CONF_API_USER],
                eed[CONF_API_SECRET],
            )
        )
        for zone, periph in enumerate(eed[CONF_PERIPH_ZONES]):
            cg.add(lien.set_periph(zone, periph))
