# Friendly Fork Runbook

This runbook documents a reusable workflow for maintaining a repository as a **friendly fork**:

- keep tracking upstream;
- keep your downstream changes;
- prevent accidental upstream pushes;
- use predictable downstream versioning.

---

## 1) Decide if the repository is a friendly fork

Use this runbook when all are true:

1. Upstream is still active.
2. You regularly sync upstream changes.
3. You carry local patches/customizations.
4. You are **not** rebranding as a new independent product.

If you are diverging permanently with a new identity, treat it as a hard fork instead.

---

## 2) Configure remotes for safe upstream sync

### Goal
- Fetch from upstream.
- Never push to upstream by accident.

### Commands
```bash
# Add upstream if missing, or update if present
git remote add upstream https://github.com/<upstream-owner>/<upstream-repo>.git 2>/dev/null || \
git remote set-url upstream https://github.com/<upstream-owner>/<upstream-repo>.git

# Make upstream push URL non-pushable
git remote set-url --push upstream DISABLED

# Block direct URL pushes to upstream (local repo config)
git config --local url.DISABLED.pushInsteadOf https://github.com/<upstream-owner>/<upstream-repo>
git config --local --add url.DISABLED.pushInsteadOf https://github.com/<upstream-owner>/<upstream-repo>.git
git config --local --add url.DISABLED.pushInsteadOf git@github.com:<upstream-owner>/<upstream-repo>.git
git config --local --add url.DISABLED.pushInsteadOf ssh://git@github.com/<upstream-owner>/<upstream-repo>.git
```

### Verify
```bash
git remote -v
git fetch --dry-run upstream
```

---

## 3) Optional extra guard: pre-push hook

Add `.git/hooks/pre-push` to reject pushes to upstream URLs:

```sh
#!/bin/sh
remote_url="${2%/}"
case "$remote_url" in
  https://github.com/<upstream-owner>/<upstream-repo>|https://github.com/<upstream-owner>/<upstream-repo>.git|git@github.com:<upstream-owner>/<upstream-repo>.git|ssh://git@github.com/<upstream-owner>/<upstream-repo>.git)
    echo "Push blocked: refusing to push to $remote_url" >&2
    exit 1
    ;;
esac
exit 0
```

Then:
```bash
chmod +x .git/hooks/pre-push
```

---

## 4) Friendly-fork versioning policy

### Principle
Keep upstream base version intact (`MAJOR.MINOR.PATCH`) and append downstream identity.

### Recommended downstream formats
- Pre-release style (strictly ordered): `X.Y.Z-<fork>.N`
- Build metadata style: `X.Y.Z+<fork>.N` (note: many resolvers treat `+...` as equal precedence)

Example:
- `5.6.3-ibiscum.1`
- `5.6.3-ibiscum.2`

---

## 5) When to increment which part

### A) Upstream releases a new version
Example: upstream `5.6.3 -> 5.6.4`

1. Rebase/merge upstream.
2. Set base version to upstream version.
3. Reset downstream counter to `.1`.

Result: `5.6.4-<fork>.1`

### B) Downstream-only release on same upstream base
Increment downstream counter only.

Example:
- `5.6.4-<fork>.1 -> 5.6.4-<fork>.2`

### C) Do not independently bump upstream major/minor/patch
Only upstream should drive `X.Y.Z` in a friendly fork.

---

## 6) Where to update version metadata

Depends on ecosystem. Typical locations:

- Autotools/C projects: `configure.ac` (`AC_INIT(..., [X.Y.Z], ...)`)
- Package manifests/spec files (`package.json`, `pyproject.toml`, `Cargo.toml`, `*.spec`, etc.)
- Runtime version scripts (`verify-gitversion`-style hooks)
- Docs (`README`, release notes/changelog)

Keep all user-visible version strings consistent.

---

## 7) Release checklist (friendly fork)

1. Sync upstream (`git fetch upstream`, rebase/merge as chosen).
2. Confirm upstream base version.
3. Apply downstream suffix bump.
4. Update changelog/release notes.
5. Run validation/test suite.
6. Tag release in your fork namespace.
7. Publish from your fork remote only.

---

## 8) Suggested repository policy snippet

Add to README:

> This repository is maintained as a friendly fork.  
> Upstream `MAJOR.MINOR.PATCH` is preserved; downstream releases are published as `X.Y.Z-<fork>.N`.

---

## 9) Worked example: dry-run, then promote integration to release branch

This example is intentionally generic so it can be reused across source repositories.

### Example target
- Friendly-fork version: `X.Y.Z-<fork>.N`
- Release tag on `<release-branch>`: `vX.Y.Z-<fork>.N`
- Integration branch: `<integration-branch>` (for example `develop`)
- Release branch: `<release-branch>` (for example `main`)

### A) Dry-run first
```bash
git fetch --all --prune
git rev-list --count origin/<release-branch>..<integration-branch>
git rev-list --count <integration-branch>..origin/<release-branch>
```

Dry-run merge in an isolated worktree:
```bash
tmp=$(mktemp -d)
git worktree add --detach "$tmp" origin/<release-branch>
( cd "$tmp" && git merge --no-ff --no-commit <integration-branch> )
( cd "$tmp" && git merge --abort )
git worktree remove --force "$tmp"
rmdir "$tmp"
```

Optional push dry-run:
```bash
git push --dry-run origin <integration-branch>:<release-branch>
```

### B) Apply version + changelog updates
1. Update all version locations listed in section 6 to `X.Y.Z-<fork>.N`.
2. Update `CHANGELOG.md` (or equivalent release notes) with the release entry.
3. Run the repository's validation commands (for example one or more of `make check`, `ctest`, `cargo test`, `npm test`):
```bash
<project-validation-command>
```

### C) Promote to release branch and tag
```bash
git checkout <release-branch>
git merge --ff-only origin/<release-branch>
git merge --no-ff <integration-branch>
git tag -a X.Y.Z-<fork>.N -m "Release X.Y.Z-<fork>.N"
```

### D) Publish
```bash
git push origin <release-branch>
git push origin vX.Y.Z-<fork>.N
```
