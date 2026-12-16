# ---------------------------------------------------------------------------
# The RPG's layer table, read by tools/check_layers.cmake (ARCHITECTURE.md
# §3.2): core <- events <- content <- world <- ecs <- domain <- session <-
# state/ui <- app. allowed_<layer> lists the other layers it may include.
# A new layer folder must be added here first.
# ---------------------------------------------------------------------------
set(allowed_core    "")
set(allowed_events  "core")
set(allowed_content "core")
set(allowed_world   "core;content")
set(allowed_ecs     "core;content;world;events")
set(allowed_domain  "core;content;world;ecs;events")
set(allowed_session "core;content;world;ecs;events;domain")
set(allowed_state   "core;content;world;ecs;events;domain;session;ui")
set(allowed_ui      "core;content;world;ecs;events;domain;session;state")
set(allowed_app     "core;content;world;ecs;events;domain;session;state;ui")
set(layers core events content world ecs domain session state ui app)
set(table_doc "ARCHITECTURE.md §3.2")
