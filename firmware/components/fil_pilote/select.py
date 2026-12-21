import esphome.codegen as cg
from esphome.components import select
import esphome.config_validation as cv

from . import CONF_FIL_PILOTE_ID, FilPilote, fil_pilote_ns

DEPENDENCIES = ["fil_pilote"]

CONF_ZONE = "zone"

# Meme ordre que l'enumeration Ordre de ordres.h : la position est le code.
ORDRES = ["confort", "arret", "hors_gel", "eco", "confort_moins_1", "confort_moins_2"]

SelectZone = fil_pilote_ns.class_("SelectZone", select.Select)

CONFIG_SCHEMA = select.select_schema(SelectZone).extend(
    {
        cv.GenerateID(CONF_FIL_PILOTE_ID): cv.use_id(FilPilote),
        cv.Required(CONF_ZONE): cv.int_range(min=1, max=8),
    }
)


async def to_code(config):
    carte = await cg.get_variable(config[CONF_FIL_PILOTE_ID])
    zone = config[CONF_ZONE] - 1
    var = await select.new_select(config, carte, zone, options=ORDRES)
    cg.add(carte.set_select(zone, var))
