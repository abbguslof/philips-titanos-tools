# Project

Current release: `0.4.30` (2026-12-22). The repository is MIT-licensed.

| Page | Use it for |
| :--- | :--- |
| [Project state](https://github.com/abbguslof/philips-titanos-tools/blob/main/STATE.md) | What is verified now, what is blocked, and the next gate. |
| [Changelog](https://github.com/abbguslof/philips-titanos-tools/blob/main/CHANGELOG.md) | Release history and test counts. |
| [Contributing](https://github.com/abbguslof/philips-titanos-tools/blob/main/CONTRIBUTING.md) | Development setup, redaction rules, and the PR checklist. |
| [Security](https://github.com/abbguslof/philips-titanos-tools/blob/main/SECURITY.md) | Threat model, disclosure, and what not to post publicly. |
| [Community](community.md) | Discussions, field reports, and support boundaries. |
| [License](https://github.com/abbguslof/philips-titanos-tools/blob/main/LICENSE) | MIT. |

## How the project is organized

- `docs/guides/` contains task-first procedures.
- `docs/research/` contains the evidence and status-labeled findings.
- `docs/reference/` contains formats, partition maps, and vocabulary.
- `evidence/` contains the redacted proof runs.
- `tools/` and `payloads/` contain the local tooling, including the WPE WebKit
  build recipes, `titan-shell`, and the `opencdm-shim`.

The product layer for a rooted TV lives in
[FreeTitan](https://github.com/abbguslof/freetitan): local home, phone remote,
Apple Home, and first-run setup. The toolkit supplies root, persistence,
research, and launcher building blocks; FreeTitan connects them into a
ready-made system.

The root [README](https://github.com/abbguslof/philips-titanos-tools#readme)
is the GitHub front door. This site is the searchable reference.
