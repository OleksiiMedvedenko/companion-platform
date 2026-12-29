# Local fact notes for dialogue

Removed from the Host on 2026-12-30. The model now recalls and checks facts itself.

The development Ollama adapter can add a short local reference to a matching
science question. The text is paraphrased from the following sources.
No user query is sent to these sites and no live fact checking occurs.

| Subject | Evidence |
|---|---|
| Rotation and orbital periods | [NASA Venus facts](https://science.nasa.gov/venus/venus-facts/) |
| Synchronous rotation and sunlight | [NASA Moon facts](https://science.nasa.gov/moon/facts/) |
| Ring composition | [NASA Saturn facts](https://science.nasa.gov/saturn/facts/) |
| Dust and ion tails | [NASA comet facts](https://science.nasa.gov/solar-system/comets/facts/) |
| Axial tilt and seasons | [NASA Earth facts](https://science.nasa.gov/earth/facts/) |
| Absorption and ocean color | [NOAA Ocean Service](https://oceanservice.noaa.gov/facts/oceanblue.html) |
| Atmospheric scattering | [NASA Space Place](https://spaceplace.nasa.gov/blue-sky/en/) |
| Vacuum exposure myths | [NASA Imagine the Universe](https://imagine.gsfc.nasa.gov/ask_astro/space_travel.html) and [BBC Science Focus](https://www.sciencefocus.com/space/everything-you-know-about-space-is-wrong) |

For a broad request choose an eligible note, avoiding topics in recently
supplied replies. For a short challenge or explanation request, present the
previous exchange as unverified user-level data and lower the sampling
temperature. Never move conversational text into system instructions.
The model still generates the answer. It can misread a note, embellish,
respond awkwardly or invent a claim outside this small collection. These
are general educational references with no diagnostic or action authority.
