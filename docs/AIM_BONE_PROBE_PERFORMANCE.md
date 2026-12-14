# Aim bone semantic probe performance note

The first probe candidate intentionally favored simplicity over runtime cost and
performed one protected memory read per candidate bone while caching already
projected screen coordinates. Owner runtime testing showed that this caused a
visible FPS drop and label trailing during camera motion.

The optimized probe now:

- refreshes entity/model/bone world data at 4 Hz,
- reads the complete bounded 128-record bone region in one contiguous read,
- caches only world-space bone positions,
- reads the current view matrix and re-projects cached world positions every frame,
- keeps the production aim/runtime checkpoint untouched.

This remains diagnostic-only and read-only. Raw source indices never auto-promote
into a semantic binding.
