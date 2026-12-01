import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import light, output
from esphome.const import CONF_OUTPUT_ID

w4l_ns = cg.esphome_ns.namespace("w4l_light")
W4LLight = w4l_ns.class_("W4LLight", light.LightOutput)

CONF_RED = "red"
CONF_GREEN = "green"
CONF_BLUE = "blue"
CONF_WARM_WHITE = "warm_white"
CONF_COLD_WHITE = "cold_white"
CONF_GAMMA = "gamma"
CONF_MIN_RGB = "min_rgb"
CONF_MIN_WHITE = "min_white"
CONF_MATCH_LUMINANCE = "match_luminance"
CONF_MIN_BRI_WHITE = "min_brightness_white"
CONF_MIN_BRI_RGB = "min_brightness_rgb"

CONFIG_SCHEMA = light.RGB_LIGHT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_OUTPUT_ID): cv.declare_id(W4LLight),
        cv.Required(CONF_RED): cv.use_id(output.FloatOutput),
        cv.Required(CONF_GREEN): cv.use_id(output.FloatOutput),
        cv.Required(CONF_BLUE): cv.use_id(output.FloatOutput),
        cv.Required(CONF_WARM_WHITE): cv.use_id(output.FloatOutput),
        cv.Required(CONF_COLD_WHITE): cv.use_id(output.FloatOutput),
        cv.Optional(CONF_GAMMA, default=2.2): cv.float_range(min=1.0, max=4.0),
        cv.Optional(CONF_MIN_RGB, default=0.01): cv.percentage,
        cv.Optional(CONF_MIN_WHITE, default=0.0005): cv.percentage,
        cv.Optional(CONF_MATCH_LUMINANCE, default=False): cv.boolean,
        cv.Optional(CONF_MIN_BRI_WHITE, default=0.07): cv.percentage,
        cv.Optional(CONF_MIN_BRI_RGB, default=0.05): cv.percentage,
    }
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_OUTPUT_ID])
    await light.register_light(var, config)
    cg.add(var.set_red(await cg.get_variable(config[CONF_RED])))
    cg.add(var.set_green(await cg.get_variable(config[CONF_GREEN])))
    cg.add(var.set_blue(await cg.get_variable(config[CONF_BLUE])))
    cg.add(var.set_warm_white(await cg.get_variable(config[CONF_WARM_WHITE])))
    cg.add(var.set_cold_white(await cg.get_variable(config[CONF_COLD_WHITE])))
    cg.add(var.set_gamma(config[CONF_GAMMA]))
    cg.add(var.set_min_rgb(config[CONF_MIN_RGB]))
    cg.add(var.set_min_white(config[CONF_MIN_WHITE]))
    cg.add(var.set_match_luminance(config[CONF_MATCH_LUMINANCE]))
    cg.add(var.set_min_bri_white(config[CONF_MIN_BRI_WHITE]))
    cg.add(var.set_min_bri_rgb(config[CONF_MIN_BRI_RGB]))
