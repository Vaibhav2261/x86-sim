# x86-sim

This repository contains a small, educational x86-like instruction set simulator implemented in C++ (`main.cpp`) and a new web-based frontend (`/web`) that runs a TypeScript port of the simulator in the browser.

Quick actions:

- To run the native simulator locally: compile `main.cpp` with your C++ compiler and run it with an assembly file (for example `test.asm`).
- To run the web UI: open `web/`, run `npm install` and `npm run dev` then open `http://localhost:3000`.

The web UI is suitable for deploying to Vercel (set the project root to `web`).
