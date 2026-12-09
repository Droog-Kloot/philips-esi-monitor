import logging
import voluptuous as vol
from homeassistant.exceptions import HomeAssistantError
from pathlib import Path
from homeassistant.const import Platform, EVENT_HOMEASSISTANT_STARTED
from homeassistant.components.http import StaticPathConfig
from homeassistant.components.frontend import add_extra_js_url

_LOGGER = logging.getLogger(__name__)
CARD_PATH = "/philips_esi_static/philips-esi-media-card.js"
CARD_URL = CARD_PATH + "?v=0.6.4"

async def async_register_card(hass):
    # Lovelace storage resources are loaded during startup.
    lovelace = hass.data.get("lovelace")
    resources = getattr(lovelace, "resources", None)
    if resources is None and isinstance(lovelace, dict):
        resources = lovelace.get("resources")
    if resources is None or not hasattr(resources, "async_create_item"):
        _LOGGER.warning("Philips ESI: Lovelace storage resources unavailable; frontend registration remains enabled")
        return
    try:
        if not getattr(resources, "loaded", True):
            await resources.async_load()
        for item in resources.async_items():
            if item.get("url", "").split("?")[0] == CARD_PATH:
                if item["url"] != CARD_URL:
                    await resources.async_update_item(item["id"], {"url": CARD_URL, "res_type": "module"})
                return
        await resources.async_create_item({"url": CARD_URL, "res_type": "module"})
    except Exception:
        _LOGGER.exception("Philips ESI: automatic Lovelace resource registration failed")

async def async_setup(hass, config):
    await hass.http.async_register_static_paths([
        StaticPathConfig("/philips_esi_static", str(Path(__file__).parent / "www"), False)
    ])
    add_extra_js_url(hass, CARD_URL)
    async def transport(call):
        target = call.data["entity_id"]
        player = next((p for p in hass.data.get("philips_esi_players", {}).values() if p.entity_id == target), None)
        if player is None or not player.available:
            raise HomeAssistantError("Philips ESI player unavailable")
        await player.async_extra_command(call.data["command"])
    hass.services.async_register("philips_esi", "transport", transport, schema=vol.Schema({
        vol.Required("entity_id"): str,
        vol.Required("command"): vol.In(["rew", "ff", "eject", "mute", "standby"]),
    }))
    if hass.is_running:
        await async_register_card(hass)
    else:
        async def started(event):
            await async_register_card(hass)
        hass.bus.async_listen_once(EVENT_HOMEASSISTANT_STARTED, started)
    return True

async def async_setup_entry(hass, entry):
    await hass.config_entries.async_forward_entry_setups(entry, [Platform.MEDIA_PLAYER, Platform.BUTTON])
    return True

async def async_unload_entry(hass, entry):
    ok = await hass.config_entries.async_unload_platforms(entry, [Platform.MEDIA_PLAYER, Platform.BUTTON])
    if ok:
        hass.data.get("philips_esi_players", {}).pop(entry.entry_id, None)
    return ok
