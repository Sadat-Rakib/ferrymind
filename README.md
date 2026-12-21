# Ferrymind

**Your AI memory, encrypted and yours.** Ferrymind is an open-source,
local-first memory layer for AI assistants. You can say “hey, it’s me” on a
brand-new assistant account, prove it with your passphrase plus a passkey on
your phone, and be remembered, without the assistant, the platform or the
account ever owning your memory.

[![CI](https://github.com/Sadat-Rakib/ferrymind/actions/workflows/ci.yml/badge.svg)](https://github.com/Sadat-Rakib/ferrymind/actions/workflows/ci.yml)
![Tests](https://img.shields.io/badge/tests-173-brightgreen)
![Node](https://img.shields.io/badge/node-%E2%89%A522-339933)
![License](https://img.shields.io/badge/license-MIT-blue)

**Website:** [ferrymind.vercel.app](https://ferrymind.vercel.app)

- [Why Ferrymind](#why-ferrymind)
- [How “hey, it’s me” works](#how-hey-its-me-works)
- [Features](#features)
- [Install](#install)
- [Quick start](#quick-start)
- [Use it from an assistant (HTTP and MCP)](#use-it-from-an-assistant)
- [CLI](#cli)
- [Self-hosting and sync](#self-hosting-and-sync)
- [Testing](#testing)
- [Project layout](#project-layout)
- [Landing page](#landing-page)
- [Contributing, security and license](#contributing)

## Why Ferrymind

Every new assistant, account or machine starts blank. You explain your job,
your projects and your preferences again, and whatever you told the last one
stays locked inside that platform.

Ferrymind turns that around. Your memory lives in an encrypted vault that you
hold. Any assistant you allow can read from it and write to it through a
small API, and a new account only gets in after you prove it is really you.
Move to another assistant tomorrow and your memory comes with you.

**Who it is for today:** AI power users who juggle several assistants or
accounts, and developers building assistants that should remember people with
their consent. Ferrymind is a TypeScript package plus a localhost HTTP server
and an MCP adapter. It is not a hosted consumer app yet, so it suits people
who are comfortable keeping a passphrase and a recovery kit.

## How “hey, it’s me” works

Recognition is a hint, never a key. Ferrymind can match hashed traits to
suggest which handle you might be, but that never unlocks anything. Opening
your vault on a fresh account takes two factors:

![Unlock flow: passphrase verified with no session, enrolled phone approves with fingerprint or face, session issued](docs/assets/hey-its-me-flow.svg)

1. **Passphrase.** Ferrymind checks it but issues **no session** yet. It
   creates a single-use approval challenge that expires.
2. **Enrolled device.** A passkey on a phone or laptop you enrolled earlier
   signs the challenge with user verification (fingerprint, face or device
   PIN).
3. **Session.** Only when both pass do you get a session token.

- **Devices can only be enrolled from a live session**, so someone holding
  just your passphrase cannot enroll their own face.
- **Challenges are single-use and expire.** Replays, tampering, the wrong
  origin or relying party, missing user verification and cloned-authenticator
  counters are all refused.
- **No biometric template is ever stored.** Only the passkey's public key is
  kept, and it travels inside encrypted exports so your enrolled device still
  approves after you import into a fresh account.
- Plain `unlock()` stays passphrase-only for same-device use and recovery.

Full contract and honest limits: [`docs/BIOMETRIC_APPROVAL.md`](docs/BIOMETRIC_APPROVAL.md).

## Features

- **Encrypted multi-identity vault.** AES-256-GCM on every memory value,
  per-identity keys wrapped with Argon2id (a PBKDF2 fallback is recorded
  explicitly, never silently). One SQLite file in WAL mode, with isolation
  tested across 50 identities.
- **Versioned, auditable memory.** Corrections supersede old values with a
  reason instead of overwriting them. Full history and an append-only audit
  log. `forget()` hard-deletes and leaves a value-free tombstone.
- **Deterministic, explainable recall.** Scored and scoped to one identity,
  with optional local embeddings and optional pretrained ONNX MiniLM
  transformer embeddings.
- **Passkey approval for new accounts.** Real WebAuthn verification (CBOR,
  COSE keys, ES256/384/512, RS256 and EdDSA signatures, counter checks)
  built in with zero extra dependencies.
- **Consent-based sharing with instant revocation.** Share one memory with
  another identity in the same vault or across vault files through
  encrypted envelopes. Revoking publishes an HMAC-signed notice to a durable
  channel that is checked before every sync pull.
- **Portable.** Encrypted export and import between accounts, assistants and
  machines, plus end-to-end encrypted sync where the server never sees
  plaintext.
- **Recovery kits.** An optional offline recovery key, so a lost passphrase
  does not have to mean lost memory. Nothing is escrowed. See
  [`docs/RECOVERY.md`](docs/RECOVERY.md).
- **Resumable workflows.** Crash-safe, idempotent steps with atomic claims,
  bounded retries and recovery across processes.
- **Three ways in.** In-process TypeScript API, a localhost HTTP/JSON server
  (`/v1` to `/v5`) and a stdio MCP adapter.

| Area | Guarantee |
|---|---|
| Encryption | AES-256-GCM per value; Argon2id-wrapped per-identity keys; no plaintext values on disk |
| Memory | Versioned; corrections supersede with a reason; `forget()` hard-deletes with a value-free tombstone |
| Recall | Deterministic, scored, explainable, identity-scoped |
| Portability | Encrypted export and import between accounts, assistants and machines |
| Sync | End-to-end encrypted; the reference server never sees plaintext; devices register and can be revoked |
| Sharing | Explicit consent on both sides; revoke and the copy is deleted |
| Recognition | Hashed traits only; a match may suggest a handle, never grant access |
| Workflows | SQLite-backed, resumable, bounded retries, completed steps never re-run |

Memory types are `fact`, `preference`, `commitment` and `correction`. Keys are
lowercase and dot-namespaced, matching `^[a-z0-9]+(\.[a-z0-9-]+)+$`, for
example `work.employer` or `food.coffee`.

**Current release:** **v4.5.0**, which adds passkey approval for
“hey, it’s me”. See [`CHANGELOG.md`](CHANGELOG.md).

## Install

You need **Node.js 22 or newer**. Ferrymind uses the built-in `node:sqlite`, so
there is no database server, API key or account to set up.

```bash
git clone https://github.com/Sadat-Rakib/ferrymind
cd ferrymind
npm install        # also builds dist/ through the prepare script
npm test           # build + full test suite
```

To use it as a dependency in another project:

```bash
npm install github:Sadat-Rakib/ferrymind
```

The only runtime dependency is `argon2`. `onnxruntime-node` is an optional
peer dependency for transformer embeddings. It is never installed for you,
and everything else works without it.

## Quick start

```typescript
import { MemoryPackage } from "ferrymind";

const pkg = new MemoryPackage({ path: "./my.vault.db" });

// 1. Create an identity once per person (passphrase of 14 characters or more)
pkg.createIdentity({
  displayName: "Alex Mercer",
  handle: "alex",
  passphrase: "a-long-passphrase-only-you-know",
});

// 2. Unlock on this device. On a new account use
//    beginHeyItsMeUnlock() -> passkey assertion -> completeHeyItsMeUnlock()
const tok = pkg.unlock({ handle: "alex", passphrase: "a-long-passphrase-only-you-know" });

// 3. Remember
pkg.remember(tok.token, {
  type: "fact",
  key: "education.school",
  value: "Cascade State University",
  source: "user-stated",
});

// 4. Recall, with a score and a reason for every result
const results = pkg.recall(tok.token, { text: "school" });

// 5. Lock when done
pkg.lock(tok.token);
pkg.close();
```

The whole API, with every type and error, is in [`SPEC.md`](SPEC.md).

## Use it from an assistant

### HTTP server

```bash
npm run serve -- --path ./my.vault.db --port 8787   # binds to 127.0.0.1 only
```

```bash
# create an identity, unlock, remember, recall
curl -s -X POST localhost:8787/v1/identities -H 'content-type: application/json' \
  -d '{"displayName":"Alex","handle":"alex","passphrase":"a-long-passphrase-only-you-know"}'
TOKEN=$(curl -s -X POST localhost:8787/v1/unlock -H 'content-type: application/json' \
  -d '{"handle":"alex","passphrase":"a-long-passphrase-only-you-know"}' | node -pe 'JSON.parse(require("fs").readFileSync(0)).token.token')
curl -s -X POST localhost:8787/v1/remember -H "authorization: Bearer $TOKEN" -H 'content-type: application/json' \
  -d '{"type":"preference","key":"food.coffee","value":"oat flat white","source":"user-stated"}'
curl -s "localhost:8787/v1/recall?text=coffee" -H "authorization: Bearer $TOKEN"
```

<details>
<summary>All endpoints (/v1 to /v5)</summary>

| Method | Path | Auth | Purpose |
|---|---|---|---|
| GET | `/health` | none | Liveness |
| POST | `/v1/identities` | none | Create identity |
| POST | `/v1/unlock` | none | Unlock, returns a token |
| POST | `/v1/lock` | Bearer | Lock and revoke the token |
| GET | `/v1/identities` | Bearer | List identities |
| POST | `/v1/remember` | Bearer | Remember a memory |
| GET | `/v1/recall?text=…` | Bearer | Recall |
| GET | `/v1/memories` | Bearer | List current memories |
| POST | `/v1/forget` | Bearer | Forget a memory |
| POST | `/v1/export` | Bearer | Export (needs `confirm: true`) |
| POST | `/v1/import` | Bearer | Import an export file |
| POST | `/v4/cross-vault/publish-revocation` | Bearer | Revoke and publish to the revocation channel |
| POST | `/v4/cross-vault/republish-revocation` | Bearer | Re-publish a stored notice |
| POST | `/v4/revocations/check` | Bearer | Poll the revocation channel and apply |
| POST | `/v4/cross-vault/accept-via-sync` | Bearer | Accept a share, refusing channel-revoked ones |
| POST | `/v4/recall-async` | Bearer | Async recall with the transformer signal |
| GET | `/v4/transformer-status` | none | Transformer availability |
| POST | `/v5/webauthn/register/begin` | Bearer | Begin passkey enrollment (live session only) |
| POST | `/v5/webauthn/register/complete` | Bearer | Complete passkey enrollment |
| GET | `/v5/webauthn/credentials` | Bearer | List enrolled credentials (public keys) |
| POST | `/v5/webauthn/credentials/revoke` | Bearer | Revoke a credential |
| POST | `/v5/hey-its-me/begin` | none | Passphrase checked; approval challenge issued, no session yet |
| POST | `/v5/hey-its-me/complete` | none | Enrolled-device assertion checked; session issued |
| POST | `/v5/hey-its-me/cancel` | none | Cancel a pending approval |

Errors always look like `{ "error": { "code", "message" } }` with the HTTP
status listed in `SPEC.md` section 7. Values, passphrases and tokens are
never logged.

</details>

### MCP (Claude, Cursor and other MCP clients)

`ferrymind mcp` speaks JSON-RPC over stdio and exposes five tools:
`list_identities`, `unlock`, `remember`, `recall` and `lock`. After
`npm install`, point your client at the built CLI:

```json
{
  "mcpServers": {
    "ferrymind": {
      "command": "node",
      "args": ["/absolute/path/to/ferrymind/dist/src/cli.js", "mcp", "--path", "/absolute/path/to/my.vault.db"]
    }
  }
}
```

The MCP adapter is a prototype. It never returns values without a valid
unlock token.

## CLI

```bash
node dist/src/cli.js serve     [--path <vault.db>] [--port <n>]
node dist/src/cli.js mcp       [--path <vault.db>]
node dist/src/cli.js seed      [--path <vault.db>] [--passphrase <p>]
node dist/src/cli.js migrate   [--path <vault.db>]
node dist/src/cli.js calibrate [--personas <n>] [--seed <n>]
```

Installed as a dependency, the same commands are available as `ferrymind`
(for example `npx ferrymind serve`). The default vault path is
`./memory.vault.db`. `seed` writes a fictional 21-fact demo user
(Alex Mercer, project Northstar) and uses a demo passphrase unless you pass
`--passphrase`.

## Self-hosting and sync

Ferrymind runs entirely on your machine. The vault is one SQLite file and the
HTTP server listens on `127.0.0.1`. To share memory between your own devices,
the package ships a reference sync server (`MemorySyncServer` in
`src/sync.ts`) that only ever stores encrypted batches. Devices register,
can be revoked, and pull revocation notices before every sync. There is no
hosted sync service yet. The conditions for one are written down in
[`docs/HOSTED_SYNC_DECISION.md`](docs/HOSTED_SYNC_DECISION.md).

Keep two things safe: your passphrase and, if you create one, your recovery
kit. Neither is stored or escrowed anywhere.

## Testing

```bash
npm test                 # build + full suite (173 tests)
npm run check:release    # versions and demo-seed allowlist agree
npm run test:seed        # fictional 21-fact demo user
npm run test:calibrate   # synthetic persona ROC calibration
npm run download-minilm  # fetch the MiniLM ONNX model (optional, hash-checked)
npm run test:transformer # real-model demo (needs the model + onnxruntime-node)
```

In a plain clone, 6 tests skip on purpose: the migration tests that need
older-version checkouts next to the repo, and the transformer tests that need
the downloaded model. A weekly CI job downloads the model and runs those. The
suite covers vault auth and token rules, versioning, recall, 50-identity
isolation, export and import round trips, workflow recovery, HTTP end to end,
adversarial passkey cases and tamper rejection. No real personal data is
committed: `check:release` makes sure the demo seed matches its allowlist.

## Project layout

```
src/            library, HTTP server, MCP adapter, CLI
  api.ts        MemoryPackage, the public API
  vault.ts      encrypted vault and key wrapping
  webauthn.ts   passkey verification
  biometric.ts  "hey, it's me" approval flow
  recall.ts     scoring and explanations
  sync.ts       encrypted sync and the reference server
test/           node:test suites
examples/       demo seed, calibration, transformer demo
docs/           architecture, security, recovery and research notes
site/           landing page (static HTML, deployed on Vercel)
scripts/        release check, model download, robotic-arm frame renderer
SPEC.md         full specification
```

## Landing page

The website lives in [`site/`](site). It is one static `index.html` with
self-hosted fonts and no build step. The robotic arm in the hero is 49
pre-rendered frames (`site/arm/`, made with `scripts/render-arm.c`) that the
page scrubs so the memory key turns to face the cursor. To deploy your own copy on Vercel,
import this repo, set **Root Directory** to `site` and the framework preset
to **Other**. Every push to `main` redeploys it.

## Contributing

Contributions of code, tests, docs and honest bug reports are welcome. See
[`CONTRIBUTING.md`](CONTRIBUTING.md).

- Questions and bugs: [GitHub Issues](https://github.com/Sadat-Rakib/ferrymind/issues)
- Security problems: please report them privately, see [`SECURITY.md`](SECURITY.md)
- Threat model: [`docs/SECURITY.md`](docs/SECURITY.md)
- Architecture: [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md)

## License

MIT © 2026 [Mir Sadat Bin Rakib](https://github.com/Sadat-Rakib). See [`LICENSE`](LICENSE).
