# Documentation

## Setup and development

- [Project overview, installation and build commands](../README.md)
- [Coding-agent handbook](../AGENTS.md)
- [Agent-driven hardware setup](AGENT_SETUP.md)
- [Sanitizers, warnings and core dumps](SANITIZERS.md)
- [Domain vocabulary](../CONTEXT.md)
- [GitHub issues](https://github.com/sshcrack/led-matrix/issues) and [Led Matrix project](https://github.com/users/sshcrack/projects/7): planned work and priorities

## Current behavior

- [Plugin development](PLUGIN_DEVELOPMENT.md)
- [Scene authoring: decisions, systems and checks for new or changed scenes](SCENE_AUTHORING.md)
- [Matrix library ownership and release workflow](MATRIX_LIBRARY.md)
- [Scene execution, previews and offload contracts](SCENE_EXECUTION.md)
- [Automatic visual journeys](automatic-journeys.md)
- [Home detection](HOME_DETECTION.md)
- [Web UI architecture and plugin UI extensions](WEB_UI.md)
- [Pi package: contents, service user, installed paths](PACKAGING.md)
- [Transactional updates and recovery](transactional-updates.md)
- [Debug symbols of the Pi package](DEBUG_SYMBOLS.md)
- [Releases and the desktop app](RELEASES.md)
- [Spotify setup](../plugins/SpotifyScenes/README.md)
- [Shader authoring](../plugins/Shadertoy/SHADER_AUTHORING.md)

## Investigations and historical evidence

These retain dated findings and measurements. Test totals and timings apply to
those runs; consult source and current test output for the present revision.

- [Pi frame pacing and receiver cost](pi-frame-pacing.md)
- [Transition performance](transition-performance.md)
- [Compiler flags on the Pi](compiler-flags.md)
- [Memory-safety tooling and original audit findings](memory-safety-report.md)
- [State-machine inventory](implicit-state-machines.md) (source links refer to its audited revisions)
- [CI caches and release reuse](ci-performance.md)
