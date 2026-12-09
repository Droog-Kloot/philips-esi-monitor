# Home Assistant V0.5.1

Copy custom_components/philips_esi into /config/custom_components/philips_esi. Add to configuration.yaml (merge with any existing media_player list):

```yaml
media_player:
  - platform: philips_esi
    name: Philips 900 Series
    topic: philips_esi/esi-REPLACE_WITH_CHIP_ID
```

Find the exact node ID in ESP Settings. Restart Home Assistant. Add the media-control card for the resulting entity. Transport buttons depend on source. State is idle as a UI placeholder, not actual playback telemetry. Source after TX is optimistic, observed messages can update it. Mute remains a separate MQTT toggle button because its state is unknown.

For press-and-hold volume, install the optional local dashboard card below. Firmware accepts hold_up / hold_down renewed every 400 ms, hold_stop on release; 900 ms firmware timeout. Commands must not be retained.

Copy homeassistant/philips-esi-volume.js to /config/www/philips-esi-volume.js and register /local/philips-esi-volume.js as a JavaScript module dashboard resource. Add manual card:

```yaml
type: custom:philips-esi-volume
topic: philips_esi/esi-REPLACE_WITH_CHIP_ID
```

Not yet tested against a running HA instance. Existing MQTT discovery buttons remain available.
