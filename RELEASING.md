# Releasing anarchy-a

Publishing a GitHub Release does everything:

| Workflow file | What it does | Result |
| --- | --- | --- |
| `.github/workflows/python-publish.yml` | checks tag == version, builds the sdist, Linux and macOS wheels, tests the wheels on each platform, publishes | https://pypi.org/project/anarchy-a/ and the same files attached to the release |
| `.github/workflows/docker-deploy.yml` | builds a multi-arch image (amd64, arm64) and pushes it | `fourzerosix/anarchy-a` on Docker Hub and `ghcr.io/fourzerosix/anarchy-a`, tags `X.Y.Z`, `X.Y`, `X`, `latest` |
| `.github/workflows/static.yml` | compiles the program to WebAssembly and builds the site | https://fourzerosix.github.io/anarchy-a/ (also on pushes to main) |
| `.github/workflows/ci.yml` | tests on every push and pull request | green badge |

## One-time setup

Most of this is already in place from 1.x. The tag rule in step 3 probably is not.

1. **PyPI trusted publishing**: owner `fourzerosix`, repository `anarchy-a`, workflow `python-publish.yml`, environment `pypi`.
   This is what published 1.0.7. PyPI checks the file name, so do not rename the workflow.
2. **GitHub environment** `pypi`: Settings > Environments. Under "Deployment branches and tags", no restriction, or a tag rule `v*`.
3. **GitHub Pages**: Settings > Pages > Source: **GitHub Actions**. Then Settings > Environments > `github-pages` >
   Deployment branches and tags > add a **tag** rule `v*`. The default only allows `main`, which blocks the deploy that a release starts.
   Or from a shell:

   ```bash
   gh api -X POST repos/fourzerosix/anarchy-a/environments/github-pages/deployment-branch-policies -f name='v*' -f type=tag
   ```

   (The push to `main` deploys the site anyway, so nothing is lost if you skip this. You just get a red X.)
4. **Docker Hub**: repository secrets `DOCKERHUB_USERNAME` and `DOCKERHUB_TOKEN`. Without them only GHCR is published.
5. **GHCR visibility**: after the first push, https://github.com/fourzerosix?tab=packages > anarchy-a > Package settings > Public.

## Every release

```bash
make bump V=2.0.1              # changes the version everywhere and adds a CHANGELOG section
$EDITOR CHANGELOG.md           # describe the changes
git commit -am "Release 2.0.1" && git push
make release-check             # versions agree, tree is clean, tag is free
gh release create v2.0.1 --generate-notes
```

Images changed? Run `make media` before you commit.

Want a rehearsal? This builds and tests every wheel and publishes nothing:

```bash
gh workflow run python-publish.yml
```

The Mac runners are Intel, so the Apple silicon half of the wheel is built and checked but not run there.
Try it on a real one before a big release: `gh run download RUN_ID -n dist-macos`.

## If something fails

| Symptom | Fix |
| --- | --- |
| PyPI: "invalid-publisher" | The publisher on PyPI does not match owner, repo, workflow name or environment exactly |
| PyPI: "File already exists" | PyPI never accepts the same version twice. Bump and release again |
| "Tag does not match VERSION" | Run `make bump`, push, delete the release and tag, create them again |
| Pages: "Tag vX is not allowed to deploy to github-pages" | Add the tag rule `v*`, see above |
| "The job was not acquired by Runner of type hosted" | GitHub is out of that kind of runner. `gh run rerun RUN_ID --failed` picks up where it stopped. Do not delete the release or bump the version |
| Docker Hub login fails | Re-create the token. The username is your Docker Hub login, not your email |
| Need the logs | `gh run list --limit 5` then `gh run view RUN_ID --log-failed` |
