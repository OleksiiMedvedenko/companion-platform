# ADR-0009 — Shared pose model and two face renderers

Date: 2026-12-14 | Status: Accepted for I-005.2

## Context

The first SVG prototype established the shape and interaction direction, but expression changes were abrupt, idle motion was limited, and the pixel style retained solid eye shapes. Design review requires fluid pose blending, animated emotion markers and a true dotted display style before further Studio integration.

## Decision

Replace the face SVG rendering implementation from ADR-0008 with Canvas 2D. Keep the React component boundary and the 320 × 240 logical display. Author compatible closed cubic contours for the eyes and mouth; interpolate their control points and derive a bounded frame from a deterministic animation model. Draw the same frame as gradient-filled contours or sampled round dots. Draw emotion glyphs separately so pose transitions, idle motion and effects have independent timing.

Use a single cancellable requestAnimationFrame loop rather than one React state update per frame. Respect reduced motion, visibility and the explicit motion toggle. Keep preview state independent of host behavior and device commands. No new runtime or test packages.

Move face refinement ahead of Studio layout work in AC-004; keep live event controls and dialogue in their original later slices. Back off host polling on connection failure while preserving loopback-only access.

## Consequences

Geometry, animation and drawing are independently testable. Canvas rendering needs browser visual checks in addition to pure model tests. Dot sampling is a visual skin, not a claim about a physical LED panel. Firmware will need its own renderer and performance measurements. Existing backend contracts and local-only policy remain unchanged.
