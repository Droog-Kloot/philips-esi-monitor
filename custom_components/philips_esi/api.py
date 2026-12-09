import asyncio
from homeassistant.helpers.aiohttp_client import async_get_clientsession

class EsiAPI:
    def __init__(self, hass, host):
        self.session = async_get_clientsession(hass)
        self.url = "http://" + host.rstrip("/")
        self.lock = asyncio.Lock()

    async def info(self):
        async with asyncio.timeout(5):
            async with self.session.get(self.url + "/api/info") as response:
                response.raise_for_status()
                return await response.json()

    async def command(self, action, **data):
        async with self.lock:
            for attempt in range(3):
                async with asyncio.timeout(5):
                    async with self.session.post(self.url + "/api/command", data={"action": action, **{k: str(v) for k,v in data.items()}}) as response:
                        if response.status != 409 or attempt == 2:
                            response.raise_for_status()
                            return
                await asyncio.sleep(.15)
