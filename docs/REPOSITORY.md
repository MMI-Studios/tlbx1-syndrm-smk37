# Repository boundaries

SynDRM is an independent repository used as a submodule of TLBX-1.
Source, tests, web UI, build scripts, board/display dependencies
and license notices live here. Builds use the local `vendor/` tree, not sibling
firmware projects or the private desktop checkout.

Compilers are separate prerequisites: see [README](../README.md#build).
Official M-VAVE firmware is a user-supplied packaging input; follow
[stock input instructions](../assets/stock/README.md). It stays ignored.
Build products, downloaded tools, WASM output and generated updater manifests
also stay ignored; required vendored source inputs remain eligible for tracking.

## Parent and publication

The parent tracks the repository URL and a pinned commit. Publish child
commits before sharing parent changes that reference them. The generated
sample bank ships in source headers. Regeneration requires the local sample
masters, which are excluded along with the originals.

A public remote must point only to this repository. Preserve
[licensing and attribution](../LICENSING.md). The shared parent simulator host
is optional; the README's local HTTP-server instructions work independently.
