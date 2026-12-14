# ADR-0008 — Local Studio and procedural face preview

Date: 2026-12-14 | Status: Accepted for I-005.1

## Context

AC-004 needs a simulator that can be developed before device delivery. The host already owns event processing, policy and state. The browser should not create a second behavior engine or require a real model provider.

## Decision

Create `src/Companion.Web` as a React/TypeScript/Vite application in the existing repository. Use a typed, validated HTTP read client and a loopback-only Vite development proxy. Do not change host origin policy or expose the development API over the network. The first slice reads `/api/state` and provides a clearly labeled local expression lab; no write requests. Poll sequentially with cancellation and timeout; discard state on connection failure. Later live interaction must use host commands and enforce stale response and generation handling.

Render an original face in SVG using a 320 × 240 viewBox and independent semantic pose geometry. Keep appearance configuration and random idle presentation separate from domain state. Use React effects with cleanup, reduced-motion support and deterministic random-source tests. The browser has no authority to produce physical output. Default blue; optional pixel accents and palette. See `FACE-DESIGN.md`.

Use React state, CSS Modules for face styling, plain CSS for the shell, typed locale catalogs and the existing fetch API. Node's built-in test runner covers pure TypeScript logic in this slice. Vite/TypeScript/ESLint provide build, type and lint checks. Defer TanStack Query, i18next, Vitest/Testing Library and Playwright until live query/mutation orchestration or component/browser test needs justify them. Commit the npm-generated lockfile before merging the frontend; CI uses `npm ci`.

## Consequences

The preview can run offline and is useful without a host. Its appearance can differ from host emotion, and that distinction is explicit. No API changes, physical capability claims or persistence are introduced. A real face renderer for firmware will require separate performance and compatibility testing.

Renderer choice updated by [ADR-0009](0009-expressive-face-renderer.md) in I-005.2; the Studio and API boundaries remain in force.
