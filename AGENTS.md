# Agent contract

The Product Owner approves requirements, architectural decisions and merges. The [Engineering Bible](docs/ENGINEERING_BIBLE.md), its normative specifications and explicitly approved ADRs govern implementation. A task contract narrows reading and implementation scope, **never** requirement applicability. Proposals, issues, diagrams, examples, generated summaries and tests cannot override normative requirements. Report conflicts and obtain an approved resolution before implementing conflicting behavior.

## Development-line routing (1.1.x)

This branch is the unreleased 1.1.0 line. For 1.1 work packages, reconcile against the current development target `develop/1.1.0` rather than stable `main` wherever this contract refers to the current implementation baseline. Create feature branches from its current tip and target it with PRs. This routing clarification changes no normative safety, authorization or acceptance requirements. The stable 1.0.x line remains on main until promotion; applicable stable fixes must be forward-ported through separately reviewed PRs and verified on both lines. See the [unreleased architecture and maintenance rules](docs/architecture/CONNECTIVITY_AND_RESEARCH_1_1.md). Never publish development Pages or merge without owner approval.

## Engineering method

BreatheSense applies specification-driven software engineering to AI-assisted development. The Product Owner owns the architecture and architectural decisions. ChatGPT supports research, specifications, task preparation, architectural documentation and independent review. Codex or Claude implements bounded tasks and focused tests. GitHub is the versioned source of truth; GitHub Actions runs comprehensive applicable verification; the Product Owner approves and merges. AI review does not replace human or independent scientific review.

```mermaid
flowchart TD
 A["Engineering Bible: normative baseline"] --> B["Functional and technical specifications"]
 A --> C["Approved ADRs"]
 B --> D["Implementation Task Contract: requirements, files, constraints, pseudocode, tests"]
 C --> D
 R["ChatGPT: research, design and task preparation"] --> D
 D --> E["Codex / Claude: scoped implementation and focused tests"]
 E --> F["GitHub Actions: full applicable verification"]
 E --> G["ChatGPT: independent conformity and diff review"]
 F --> H["Product Owner: approval and merge"]
 G --> H
 G -->|Corrections needed| E
 H --> I["Versioned GitHub baseline"]
 I -.-> A
 classDef norm fill:#e2f2e8,stroke:#42866d,color:#214f3b
 classDef task fill:#e0eefb,stroke:#487ca1,color:#183b55
 class A,B,C norm
 class D,E task
```

## Non-negotiable invariants

- Use a single portable C++17 core, deterministic clock-injected host tests and same source compiled for device and browser/WASM. No independent JS controller.
- Use a single reproducible C6 target stack; verify vendor APIs, pins and licensing, pin versions. No fake hardware success; separate mock, build, physical and clinical results.
- Adaptive feature OFF on physical device until H0/G1, stop verification and reviewed protocol; simulation may exercise it explicitly. Do not interpret a software test as clinical validation.
- Deliver actual BLE HRS client, radar adapter, RGB/BH1750, local browser UI, reports and virtual lab in C1; no mandatory Home Assistant or Apple app.
- No automatic session start (sole exception, approved by the Product Owner on 2026-12-09: the continuous fixed-guidance bench profile of [ADR-007](docs/adr/ADR-007_RECURRING_STANDALONE_STARTUP.md) after a deliberate USB power-on), diagnosis, target BPM, forced breathing or HRV optimization. STOP always wins.
- Open a PR; do not merge without owner approval. Report tests, command outputs, coverage of acceptance IDs, unresolved gates, dependencies, flash/recovery steps and resource measurements. Keep documentation synchronized. If blocked, preserve safe modes and report the blocker; never silently relax a criterion.

Preserve existing physical hue, authorization, reset and fallback policies. Product proposals do not unlock them. Preserve separate session, recording, sensor and sharing consent, licensing, third-party obligations and CLA review.

## Context selection

**Every implementation task:** read this file, the current [Engineering Bible](docs/ENGINEERING_BIBLE.md), [Safety](docs/safety/SAFETY_SPEC.md), [Evidence limits](docs/science/SCIENTIFIC_EVIDENCE.md), [Privacy](docs/telemetry/PRIVACY_SPEC.md) and [Acceptance criteria](docs/validation/ACCEPTANCE_CRITERIA.md). Review the [specification map](docs/engineering/SPECIFICATION_MAP.md) and applicable [traceability rows](docs/engineering/REQUIREMENTS_TRACEABILITY.md). Read all actual normative sections relevant to the change, including dependent interfaces and applicable ADRs, not merely issue summaries. The task specifies additional reading and why it applies.

Use the contract's baseline SHA to detect staleness, not to pin work to obsolete requirements. Reconcile with current main, comparing affected specifications, ADRs, interfaces and files. Expand reading whenever impact is unclear, dependencies cross areas, a test fails, a new decision is needed or sources disagree. For broad or safety-critical changes, review all necessary linked normative documents; if scope cannot be bounded, perform the complete normative review. No token-saving rule may limit necessary context.

## Implementation Task Contract

Use the [issue form](.github/ISSUE_TEMPLATE/implementation.yml) or equivalent Markdown:
1. Objective, reviewed baseline SHA, approved scope, non-goals and dependencies.
2. Applicable requirement IDs or exact section anchors, acceptance IDs, ADR status and normative links.
3. Files to inspect/change, symbols, interfaces, downstream consumers and scope boundaries.
4. Decision logic/pseudocode, expected behavior, candidate versus approved constants, failure and STOP cases.
5. Focused tests, assertions, full applicable CI and separate physical/clinical checks.
6. Documentation impact, traceability and pending owner decisions.

Legacy issues require equivalent reviewed clarification before new implementation. If a contract is incomplete, stale or contradictory, inspect additional sources and surface missing decisions; do not guess. Avoid duplicate work. One coherent PR per approved implementation slice; no unrelated redesign.

## Verification and review

- Run relevant local unit, contract, replay, browser and build checks as necessary for the change, including negative/regression cases.
- GitHub Actions runs the full applicable automated suite. Follow [CI policy](docs/CI_POLICY.md); do not change classification to save time. Do not duplicate the entire pipeline locally when CI covers it, unless debugging, missing coverage or risk requires it. Required checks cannot be skipped; mark unavailable checks NOT RUN.
- Use the [PR template](.github/pull_request_template.md). Report exact commit, requirement/acceptance coverage, commands, actual results, artifacts, dependency/resource/flash/recovery impact where relevant and unresolved gates. Separate local, CI, physical and clinical results.
- ChatGPT or another reviewer inspects actual diff, applicable specifications and tests, checks semantic conformity, and updates documentation/traceability from actual behavior. The agent flags documentation impact and includes interface/schema/safety changes in the same reviewed change set when necessary. Required docs and checks must be complete before merge.
- The Product Owner reviews unresolved risks, rights/CLA and applicable gate evidence. No autonomous approval or merge. Passing CI is software evidence, not medical or physical validation.

This method reduces repeated context loading and redundant work, not requirements, review or verification. No quantitative savings are claimed until measured.

## Embedded resource budgets and regression prevention

For runtime, memory, telemetry or concurrent-task changes, assess the five measurements in the [validation plan](docs/validation/VALIDATION_PLAN.md#embedded-resource-regression-checks): static RAM, task stack high-water marks, minimum free heap and largest free block, worst-case processing time, and renderer frequency/jitter/missed deadlines. Compare against the accepted baseline. Functional modularity must include computational resource isolation. Keep diagnostic consumers off the critical control path; avoid large stack temporaries and unnecessary copies. Justify any stack increase.

Use local checks only when needed to diagnose or verify the specific change. Commit and push; GitHub Actions handles full applicable verification and firmware packaging. Do not duplicate CI or generate redundant reports. If physical measurements cannot be performed, mark NOT RUN and give concise reproduction instructions. Documentation-only changes do not require hardware resource measurements.

## AI assistance and attribution

AI tools operate as engineering assistants under human project ownership and governance. This applies equally to every AI-assisted development tool.

AI assistance is disclosed centrally in the project documentation. Do not add automated AI signatures, promotional footers, private session URLs or AI co-author trailers to commits, pull requests, issues, source code or documentation.

Keep engineering records factual, concise and focused on the project.

Preserve legally required attribution, third-party notices and accurate provenance.

Do not modify existing Git history without explicit Product Owner approval.
