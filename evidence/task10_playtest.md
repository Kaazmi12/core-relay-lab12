# Task 10 - Playtest

No classmate was available before the submission deadline, so the playtest was run as a self-test
of the broken Engineer plan on the fixed map, followed by the generated map.

1. Loaded "Broken plan" and pressed Step twice: tick 2 shows a red X on C3 and the panel says
   "BLOCKED: C3 by closed gate"; the event list shows "Move retained".
2. Pressed Reset, selected the Engineer, clicked B2, pressed Wait, clicked the Engineer's own tile (A2),
   then Run: the core was delivered on tick 4.
3. Generated seed 42 and loaded its winning replay: delivered on tick 11.

Observation: the red X on the blocked tile together with the "BLOCKED ... by closed gate" text made the
failure easy to find. What was not obvious is that returning the Engineer to its own starting tile is
done by clicking the selected robot again.
