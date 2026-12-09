from homeassistant.components.button import ButtonEntity
from homeassistant.helpers.device_registry import DeviceInfo
from homeassistant.exceptions import HomeAssistantError
from .api import EsiAPI

async def async_setup_entry(hass, entry, async_add_entities):
    async_add_entities([EsiButton(hass,entry,a,n) for a,n in [("mute","Mute toggle"),("standby","Standby (experimental)"),("volup","Volume up"),("voldown","Volume down")]])

class EsiButton(ButtonEntity):
    _attr_has_entity_name = True
    def __init__(self,hass,entry,action,name):
        self.api = EsiAPI(hass,entry.data["host"])
        self.action = action
        self._attr_name = name
        self._attr_unique_id = entry.data["node"]+"_"+action
        self._attr_device_info = DeviceInfo(identifiers={("philips_esi",entry.data["node"])},name=entry.title,manufacturer="Philips / DIY",model=entry.data["model"])

    async def async_press(self):
        try:
            await self.api.command(self.action)
        except Exception as exc:
            raise HomeAssistantError("ESI command failed") from exc
