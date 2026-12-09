from homeassistant.components.media_player import MediaPlayerEntity, MediaPlayerEntityFeature, MediaPlayerState
from homeassistant.helpers.device_registry import DeviceInfo
from homeassistant.exceptions import HomeAssistantError
from .api import EsiAPI
from homeassistant.helpers import entity_platform
import voluptuous as vol

DECKS = {"CD": (4,"cd"), "DCC": (7,"dcc"), "Tape": (2,"tape")}
SOURCES = ["CD","DCC","Tape","Tuner","Phono","TV/AUX"]

async def async_setup_entry(hass, entry, async_add_entities):
    async_add_entities([PhilipsESI(hass, entry)], True)
    platform = entity_platform.async_get_current_platform()
    if not hass.services.has_service("media_player", "philips_esi_transport"):
        platform.async_register_entity_service("philips_esi_transport", {vol.Required("command"): vol.In(["rew", "ff", "eject", "mute", "standby"])}, "async_extra_command")

class PhilipsESI(MediaPlayerEntity):
    _attr_state = MediaPlayerState.IDLE
    _attr_available = False
    _attr_source_list = SOURCES

    def __init__(self, hass, entry):
        self.api = EsiAPI(hass, entry.data["host"])
        self.decks = {k:v[0] for k,v in DECKS.items() if entry.data.get(v[1], True)}
        self._attr_name = entry.title
        self._attr_unique_id = entry.data["node"] + "_player"
        self._attr_device_info = DeviceInfo(identifiers={("philips_esi",entry.data["node"])}, name=entry.title, manufacturer="Philips / DIY", model=entry.data["model"])
        self._attr_source = None

    @property
    def supported_features(self):
        f = MediaPlayerEntityFeature.SELECT_SOURCE | MediaPlayerEntityFeature.VOLUME_STEP
        if self.source in self.decks:
            f |= MediaPlayerEntityFeature.PLAY | MediaPlayerEntityFeature.PAUSE | MediaPlayerEntityFeature.STOP | MediaPlayerEntityFeature.NEXT_TRACK | MediaPlayerEntityFeature.PREVIOUS_TRACK
        return f

    async def async_update(self):
        try:
            info = await self.api.info()
            self._attr_source = info["source"] if info["source"] in SOURCES else None
            self._attr_available = True
            self._attr_extra_state_attributes = {"firmware":info["version"],"lost_edges":info["lost_edges"],"free_heap":info["heap"],"playback_status_verified":False,"transport_available":self.source in self.decks,"eject_available":self.source == "CD" and self.source in self.decks}
        except Exception:
            self._attr_available = False

    async def send(self, action, **data):
        try:
            await self.api.command(action, **data)
        except Exception as exc:
            raise HomeAssistantError("ESI command failed") from exc

    async def async_select_source(self, source):
        if source in SOURCES:
            await self.send("source", value=source)
            self._attr_source = source
            self._attr_extra_state_attributes = {**(self._attr_extra_state_attributes or {}), "transport_available":source in self.decks,"eject_available":source == "CD" and source in self.decks}
            self.async_write_ha_state()

    async def async_volume_up(self):
        await self.send("volup")

    async def async_volume_down(self):
        await self.send("voldown")

    async def transport(self, code):
        if self.source in self.decks:
            await self.send("transport", addr=self.decks[self.source], cmd=code)

    async def async_media_play(self):
        await self.transport(53)

    async def async_media_pause(self):
        await self.transport(48)

    async def async_media_stop(self):
        await self.transport(54)

    async def async_media_next_track(self):
        await self.transport(32)

    async def async_media_previous_track(self):
        await self.transport(33)

    async def async_extra_command(self, command):
        if command in ("mute", "standby"):
            await self.send(command)
        elif command == "eject":
            if self.source == "CD" and self.source in self.decks:
                await self.transport(45)
        elif command in ("rew", "ff"):
            await self.transport({"rew":50,"ff":52}[command])
