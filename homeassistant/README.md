# V0.6.0 — Home Assistant GUI integration

Update ESP firmware to 0.6.0 first. In HACS add https://github.com/Droog-Kloot/philips-esi-monitor as a custom repository, category Integration. Download the default branch if offered (no release tag yet). Alternatively copy custom_components/philips_esi into /config/custom_components/philips_esi. Remove the old platform: philips_esi YAML block before restarting HA. Settings > Devices & services > Add integration > Philips ESI. Enter ESP IPv4 address or hostname, name and connected decks. mDNS discovery is also implemented. No MQTT required for the new integration. Existing MQTT discovery remains enabled if configured.

Native media player supports source, volume steps and source-dependent transport. Mute and standby are separate buttons; state is unknown. Source feedback is optimistic after transmission and updated by observed frames. Idle is a placeholder, not actual playback state. FR931 commands not validated. Existing optional MQTT hold-volume card still requires manual resource registration and MQTT; native press-and-hold is not implemented. HTTP API is unauthenticated; trusted isolated LAN only. Firmware and HA integration not compiled or runtime tested. HACS installation not verified and repository not in default catalog.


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
