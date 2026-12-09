import logging
from pathlib import Path
from homeassistant.const import Platform
from homeassistant.components.http import StaticPathConfig
from homeassistant.components.frontend import add_extra_js_url

_LOGGER = logging.getLogger(__name__)
CARD_URL = "/philips_esi_static/philips-esi-media-card.js?v=0.6.2"

async def async_setup(hass, config):
    await hass.http.async_register_static_paths([
        StaticPathConfig("/philips_esi_static", str(Path(__file__).parent / "www"), False)
    ])
    add_extra_js_url(hass, CARD_URL)
    return True

async def async_setup_entry(hass, entry):
    await hass.config_entries.async_forward_entry_setups(entry, [Platform.MEDIA_PLAYER, Platform.BUTTON])
    return True

async def async_unload_entry(hass, entry):
    return await hass.config_entries.async_unload_platforms(entry, [Platform.MEDIA_PLAYER, Platform.BUTTON])
