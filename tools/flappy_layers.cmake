# ---------------------------------------------------------------------------
# Flappy's layer table, read by tools/check_layers.cmake (docs/flappy/PLAN.md):
# core <- events <- content <- ecs <- domain <- session <- state <- app.
# allowed_<layer> lists the other layers it may include. Here until Flappy
# moves to games/flappy (restructure R04), which moves it to
# games/flappy/layers.cmake.
# ---------------------------------------------------------------------------
set(allowed_core    "")
set(allowed_events  "core")
set(allowed_content "core")
set(allowed_ecs     "core;content;events")
set(allowed_domain  "core;content;ecs;events")
set(allowed_session "core;content;ecs;events;domain")
set(allowed_state   "core;content;ecs;events;domain;session")
set(allowed_app     "core;content;ecs;events;domain;session;state")
set(layers core events content ecs domain session state app)
set(table_doc "docs/flappy/PLAN.md")
