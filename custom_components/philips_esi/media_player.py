"""MQTT-backed Philips ESI media player."""
import voluptuous as vol
from homeassistant.components import mqtt
from homeassistant.components.media_player import MediaPlayerEntity, MediaPlayerEntityFeature, MediaPlayerState, PLATFORM_SCHEMA
from homeassistant.helpers import config_validation as cv

PLATFORM_SCHEMA = PLATFORM_SCHEMA.extend({vol.Required("topic"): cv.string, vol.Optional("name", default="Philips 900 Series"): cv.string})
SOURCES = ["CD", "DCC", "Tape", "Tuner", "Phono", "TV/AUX"]
DECKS = {"CD": 4, "DCC": 7, "Tape": 2}

async def async_setup_platform(hass, config, async_add_entities, discovery_info=None):
    async_add_entities([PhilipsESI(config["topic"].rstrip("/"), config["name"])])

class PhilipsESI(MediaPlayerEntity):
    _attr_should_poll = False
    _attr_source_list = SOURCES
    _attr_state = MediaPlayerState.IDLE
    _attr_available = False

    def __init__(self, topic, name):
        self.topic = topic
        self._attr_name = name
        self._attr_unique_id = topic
        self._attr_source = None

    @property
    def supported_features(self):
        features = MediaPlayerEntityFeature.SELECT_SOURCE | MediaPlayerEntityFeature.VOLUME_STEP
        if self.source in DECKS:
            features |= (MediaPlayerEntityFeature.PLAY | MediaPlayerEntityFeature.PAUSE | MediaPlayerEntityFeature.STOP | MediaPlayerEntityFeature.NEXT_TRACK | MediaPlayerEntityFeature.PREVIOUS_TRACK)
        return features

    async def async_added_to_hass(self):
        await super().async_added_to_hass()
        def source_message(msg):
            self._attr_source = msg.payload if msg.payload in SOURCES else None
            self.async_write_ha_state()
        def availability(msg):
            self._attr_available = msg.payload == "online"
            self.async_write_ha_state()
        self.async_on_remove(await mqtt.async_subscribe(self.hass, self.topic + "/source", source_message, 0))
        self.async_on_remove(await mqtt.async_subscribe(self.hass, self.topic + "/availability", availability, 0))

    async def send(self, payload, suffix="/command"):
        await mqtt.async_publish(self.hass, self.topic + suffix, payload, qos=0, retain=False)

    async def async_select_source(self, source):
        if source in SOURCES:
            await self.send(source, "/source/set")

    async def async_volume_up(self):
        await self.send("volup_a")

    async def async_volume_down(self):
        await self.send("voldown_a")

    async def transport(self, code):
        if self.source in DECKS:
            await self.send(f"{DECKS[self.source]}:{code}")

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
