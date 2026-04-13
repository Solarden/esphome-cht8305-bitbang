import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID

CODEOWNERS = ["@Solarden"]

cht8305_bitbang_ns = cg.esphome_ns.namespace("cht8305_bitbang")
CHT8305BitbangComponent = cht8305_bitbang_ns.class_(
    "CHT8305BitbangComponent", cg.PollingComponent
)

CONF_SDA_PIN = "sda_pin"
CONF_SCL_PIN = "scl_pin"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(CHT8305BitbangComponent),
        cv.Required(CONF_SDA_PIN): cv.int_range(min=0, max=28),
        cv.Required(CONF_SCL_PIN): cv.int_range(min=0, max=28),
    }
).extend(cv.polling_component_schema("60s"))


async def to_code(config):
    var = cg.new_Pvariable(
        config[CONF_ID], config[CONF_SDA_PIN], config[CONF_SCL_PIN]
    )
    await cg.register_component(var, config)
