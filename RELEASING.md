# Release process

The project is published under GPL-3.0-only. Each release includes a portable Windows x64 package, corresponding source and SHA-256 checksums. No personal INI profiles belong in a release.

## First repository setup

1. Create a public GitHub repository named `SimRig-Video-Router` (empty, no initial README, license or gitignore; those files are included here).
2. Populate its default branch from the complete project folder. Use git or GitHub Desktop; make sure the hidden `.github/workflows/build.yml` and `.gitignore` are included. Do not upload a single zipped source folder, `bin`, `dist`, AppData or personal profiles.
3. Check the Actions tab. The Windows build should compile the executable, run geometry/settings/profile-path/matching/shader tests, and upload the three downloadable assets as a workflow artifact.
4. Test the portable binary on a Windows 11 x64 PC without Visual Studio installed. In particular test the GPU filter and two outputs.

## Create a release

Every source version is identified by its matching Windows EXE ProductVersion. For the current patch this is `1.0.2`.

From the repository folder in a terminal:

```powershell
git tag -a v1.0.2 -m "SimRig Video Router 1.0.2"
git push origin v1.0.2
```

The tag workflow repeats the build and tests, rejects a version mismatch, verifies the archive checksums, and creates a **draft** GitHub release with:

- `SimRigVideoRouter_v1.0.2_Win64.zip`
- `SimRigVideoRouter_v1.0.2_Source.zip`
- `SHA256SUMS.txt`

Open Releases, inspect the draft, download and test its binary, edit the release notes, and publish it when satisfied. The public download is then available through the repository's Releases page. A binary release is never published automatically by the workflow. Do not push another version tag without first updating `src/version.rc`, the UI version, CMake project version, README and changelog. Do not reuse a published release tag.

## Build and package locally

On your developer PC, open the repository's `Create-Release.cmd` (or run `Build.cmd` followed by `Package-Release.ps1` in PowerShell). This builds and tests the project and places the same three files in `dist`. If local PowerShell execution policy blocks the script, inspect the source and use your organization's approved policy or simply use the GitHub-hosted workflow. Do not disable system security settings. GitHub Actions also packages the source including build scripts and the full license.

For manual publishing instead of tag automation, create a release in GitHub and attach the three tested local files, with the matching tag and an overview of changes. Avoid duplicate releases or conflicting in-progress drafts: choose one method for each version.

The source project intentionally includes no developer credentials, binaries or personal configuration. The binary archive contains only the executable and user-facing documentation. Verify the SHA-256 hashes, preserve the license, and retain the same-version corresponding source with the binary release. The automatically built binaries are not digitally signed; code signing would be a separate release step.
