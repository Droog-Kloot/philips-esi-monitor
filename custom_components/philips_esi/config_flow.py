import ipaddress
import re
import voluptuous as vol
from homeassistant import config_entries
from .api import EsiAPI

DOMAIN = "philips_esi"

class PhilipsESIConfigFlow(config_entries.ConfigFlow, domain=DOMAIN):
    VERSION = 1

    def __init__(self):
        self.host = ""

    async def async_step_zeroconf(self, discovery_info):
        self.host = str(discovery_info.host)
        try:
            info = await EsiAPI(self.hass, self.host).info()
            await self.async_set_unique_id(info["node"])
            self._abort_if_unique_id_configured(updates={"host": self.host})
        except Exception:
            return self.async_abort(reason="cannot_connect")
        return await self.async_step_user()

    async def async_step_user(self, user_input=None):
        errors = {}
        if user_input is not None:
            self.host = user_input["host"].strip()
            try:
                try:
                    ipaddress.IPv4Address(self.host)
                except ValueError:
                    if not re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9.-]{0,252}", self.host):
                        raise ValueError("Invalid host")
                info = await EsiAPI(self.hass, self.host).info()
                if not info["node"].startswith("esi-"):
                    raise ValueError("Invalid device")
            except Exception:
                errors["base"] = "cannot_connect"
            else:
                await self.async_set_unique_id(info["node"])
                self._abort_if_unique_id_configured()
                return self.async_create_entry(title=user_input["name"], data={**user_input, "host": self.host, "node": info["node"], "model": info["model"]})
        return self.async_show_form(step_id="user", data_schema=vol.Schema({
            vol.Required("host", default=self.host): str,
            vol.Required("name", default="Philips 900 Series"): str,
            vol.Optional("cd", default=True): bool,
            vol.Optional("dcc", default=True): bool,
            vol.Optional("tape", default=True): bool,
        }), errors=errors)
