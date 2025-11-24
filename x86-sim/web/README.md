# x86-sim (web)

This folder contains a minimal Next.js + TypeScript web UI and a lightweight TypeScript port of the x86-like simulator from the repository root.

Quick start (from `d:/git/x86-sim/web`):

```powershell
npm install
npm run dev
```

Open `http://localhost:3000` to edit and run assembly interactively.

Deploy to Vercel:

- Push this repository to GitHub (or connect your Git provider).
- In Vercel, create a new project and select this repo. Set the project root to `web` when prompted (or in Project Settings > General > Root Directory).
- Vercel will detect Next.js and deploy automatically. Alternatively, you can connect the repository and set the root to `web` during import.

Optional `vercel.json` note:

- A minimal `web/vercel.json` is included to help Vercel detect the Next.js framework and build configuration when the project root is `web`.

Notes:
- This is a compact educational simulator intended for teaching and small examples. It supports `mov`, `add`, `sub`, `inc`, `dec`, `mul`, `div`, logic ops, `jmp`/`je`/`jne`, `push`/`pop`/`call`/`ret`, and `print`/`printc`.
- For more complete x86 semantics consider compiling the C++ core to WebAssembly.
