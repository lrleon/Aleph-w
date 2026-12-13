# The local CI and the hybrid CI

`scripts/ci-local.sh` runs on a Linux machine, in Docker containers, the
Linux jobs of `.github/workflows/ci.yml` that decide most pull requests:
the eight `build-and-test` jobs and `sanitizers`, which the ruleset of
`master` requires (the group `required`, the default), and on request the
other sanitizers, the graph harness and the policy gates. Each job runs in
an image of the Ubuntu of its job in the CI, with the packages, the
compilers and the CMake options of that job. `scripts/ci-local.sh --help`
and `--list` give the options and the jobs.

With it, a pull request can skip in GitHub the required Linux jobs that
already passed on the machine of a maintainer: the hybrid CI.

## How it works

1. `scripts/ci-local.sh --merge` tests what the CI tests for a pull
   request: the merge of the commit into the `master` of GitHub. It runs
   only as the `scripts/ci-local.sh` of that merge, whose jobs the
   fingerprint names: commit the changes to the script, and bring
   `master` into the branch if `master` changed it.
2. With `--publish`, when the required jobs pass, it posts on the commit
   the status `ci-local/required`, whose description carries:
   - `fp=`, the fingerprint of `ci.yml` and of `scripts/ci-local.sh` in the
     merge;
   - `base=`, the `master` of the merge;
   - `tree=`, the tree of the merge that the jobs tested;
   - `img=`, the week of the images, and the versions of their compilers.

   It needs Docker and images on x86_64 (amd64), as the runners of the
   CI, and a result is recorded with the architecture of its images.
3. In the CI, the job `local-ci` looks for that status, and accepts it only
   - on a pull request of this repository, never on one from a fork;
   - with the label `ci-local`;
   - posted by a trusted user: the repository variable `CI_LOCAL_TRUSTED`,
     a list of logins separated by commas, by default the owner of the
     repository;
   - with the fingerprint, the `master` and the tree of the merge that the
     CI tests: the same commits may merge into another tree in a clone,
     with a merge driver of its own, and a result is only for its tree;
   - from images of this week or of the last.

   It waits for the status up to `CI_LOCAL_WAIT_MINUTES` (a repository
   variable, 20 by default and at most 25, within the timeout of the
   job), as long as the pull request keeps the label.
4. If it accepts it, the `build-and-test` jobs and `sanitizers` skip their
   steps and pass, so that the required checks of `master` report as
   always. Otherwise, or on any error of `local-ci`, they run in GitHub.

Everything else runs in GitHub: the policy gates, coverage, the other
sanitizers, the graph harness, the examples, macOS, Windows and Linux on
arm64. After such a pull request, the push to `master` runs every job in
GitHub ([Master after a merge](#master-after-a-merge)).

## Use

Once, create the label (a maintainer):

```bash
gh label create ci-local --description "The required Linux jobs run in the local CI"
```

Open the pull request with the label `ci-local` (`gh pr create --label
ci-local`, or the labels of its form), so that its first run of the CI
waits for the status, and then:

```bash
scripts/ci-local.sh --merge             # before pushing: the required jobs on the merge
git push
scripts/ci-local.sh --merge --publish   # after it: posts the result of the run above
```

A result that passed for the same commit, `master`, tree of the merge,
workflow and week of the images is posted without running the jobs
again, unless `--clean` asks for new builds; without the first run,
`--publish` runs them, and the status is `pending` while they run,
and a `failure` if one fails, so that the success of an earlier run of the
same merge does not stand. `--dry-run` prints the statuses instead of
posting them. If GitHub does not answer whether it has the commit, as on
an error of the service or for a request that it refuses, `--publish`
stops; if GitHub says that it has no such commit yet, `--publish` says
to push it.

The status is for the merge into the `master` of the moment. If `master`
moves before the push, `--publish` after it merges into the new one, as
the CI does. If it moves after the push, the run of the CI keeps the
merge of that push, and neither a new `--publish` nor re-running
`local-ci` gives a status for it: bring `master` into the branch and push
again, which starts a new run, and run `--merge --publish` for it; or let
the required jobs run in GitHub.

The CI does not run again when a label is added or a status posted: if
`local-ci` ended before them, re-run that job, which re-runs the required
jobs with it: `gh run rerun --job <id>`, which `--publish` prints then, or
the button of the job in GitHub.

## When the required jobs run in GitHub

- The pull request has no label `ci-local`, or comes from a fork.
- No status of a trusted user arrives within the wait.
- The status is of another merge: `master` moved, the merge changes
  `ci.yml` or `scripts/ci-local.sh` (the fingerprint), or its tree is not
  that of the merge of GitHub; or its images are older than last week.
- The label is taken off while `local-ci` waits.
- `local-ci` fails, or GitHub does not answer it.

## Keeping the local CI in step with GitHub

The jobs run inside the images, with their compilers and libraries: the
distribution and the compilers of the machine do not enter. What can
drift, and what keeps it in step:

- **The packages.** The CI installs the latest ones in every run. The
  images are built anew every week, without the cache of Docker, from the
  latest base image and packages; the first run of a week builds them,
  and a status names the week of its images, in UTC, as `local-ci`
  takes it.
- **The definition of the jobs.** `scripts/ci-local.sh` copies the jobs of
  `ci.yml` by hand. The fingerprint covers both files, so that a change to
  either needs a new local run, and the jobs in `ci.yml` and in the script
  must change together.
- **The machine.** Docker, the kernel, which the containers share (it
  changes the behaviour of the sanitizers), and the architecture, which
  must be x86_64: `--publish` refuses another one. After changing the
  machine, Docker or the kernel, run a
  commit both in the local CI and in GitHub, and compare, before trusting
  the local CI again.
- **The policy job** of `scripts/ci-local.sh all` runs on the machine,
  with its Ruby, its Doxygen (the CI uses Doxygen 1.9.8) and, for the gates
  of strict aliasing and of the guides, its GCC (the CI uses GCC 13) and the
  libraries that the tests and the examples include, on the merge with
  `--merge`; it always runs in GitHub too.

After a pull request whose required jobs the local CI ran, the push to
`master` runs every job in GitHub, so that a drift shows up at the first
merge.

## Master after a merge

When a run of `ci.yml` passes on a pull request, its job CI Success posts
on the head of the pull request the status `ci/tested-tree`, whose
description names the tree of the merge that the run checked out; CI
Platform Success posts `ci-platform/tested-tree` likewise. Each one waits for
every job that the push may skip, and posts its status only when none of
them failed or was cancelled; `scripts/test_ci_already_tested.rb` checks
that for both workflows. On a push to
`master`, the job `already-tested` of each workflow
(`scripts/ci_already_tested.rb`) looks for the pull request that the push
merges, and the push skips the jobs that the pull request ran when

- the pull request comes from a branch of this repository, not from a
  fork;
- the head of the pull request has that status, posted by GitHub Actions,
  naming the tree of the push;
- the head has no status `ci-local/required`.

The status binds the run to the tree that it tested, which the runs do
not say: a commit may head two pull requests into different branches.
`master` requires a branch to be up to date before it merges, so that
the tree of the last run of a pull request is the one that its squash
leaves on `master`.

What runs on every push to `master`:

- `coverage`, whose report on `master` is the base with which Codecov
  compares the next pull requests;
- `build-windows`, which also runs once a week and by hand, but not on
  a pull request;
- the other workflows, as the documentation and release-please.

Every job runs on `master` after a pull request from a fork, after one
whose required jobs the local CI ran, after one merged without that status
(with a red or unfinished run), and once a week: `ci.yml` on Mondays at
05:30 UTC and `ci-platform.yml` at 04:30, so that the tests that seed with
the time get new cases and a change of the images of the runners shows up.

Once a run posted the status, it stays on the head: a later run on the same
head and tree that fails or does not finish does not withdraw it, and the
push still skips what the earlier run passed. That run tested the same
tree, so no untested code is skipped, and the weekly run still runs every
job.

## Cost

On a machine of 20 cores, the first run of `required` builds the images
and every job from scratch in some 23 minutes, and a later one takes 5 to
8 minutes; the CI takes 17. The jobs keep some 35 GB of build directories
and ccache in `~/.cache/aleph-ci-local`. In GitHub, a pull request whose
status the CI accepts saves the runs of the nine required jobs, and the
caches of ccache that they save, in the 10 GB of Actions cache of the
repository.

## Local runners

The heavy Ubuntu 24.04 jobs of `ci.yml` can also run on self-hosted runners
with the label `aleph-24.04`, where a warm ccache shortens them: the 24.04
entries of `build-and-test` and `graph-harness`, `sanitizers`, `tsan`,
`cxx23-build`, `coverage`, `ranges-off` and `check-examples` with Clang.

- They go there only for the pull requests of this repository, while the
  repository variable `ALEPH_LOCAL_RUNNERS` is `on`, and `build-and-test`
  and `sanitizers` only when the local CI has not verified them already.
  The pushes to master, which check the merged result and feed the caches
  and the coverage baseline, and the pull requests from forks run on
  GitHub. With the variable off or unset, every job runs on GitHub, as
  before; turn it off when the machine is down, or those jobs wait for it.
- That condition chooses where the jobs of this repository run; it is not
  an access control. A pull request from a fork runs the workflow of its
  own branch, which can send its jobs to these runners. What keeps forks
  out is outside the workflow: Actions requires the approval of a
  maintainer for the workflows of every outside contributor, and a
  maintainer approves them only after checking that the pull request does
  not change `.github/`. The runners of a repository serve only that
  repository.
- The runners keep state from one job to the next, the ccache among it,
  and the code of a job could change what later jobs build: only code that
  the maintainers trust runs on them.
- The runners run the jobs directly on Ubuntu 24.04 for x86_64, the system
  of the GitHub image, as a user without sudo. The steps that install
  packages, that use sudo or that restore the ccache of GitHub skip on them
  (`runner.environment == 'self-hosted'`), so the machine has the packages
  of those steps installed and GCC 13, the `g++` of the image, first in the
  `PATH` of the runners. The jobs keep their ccache in
  `~/.cache/ccache-aleph` of the runners' user, and Clang builds GoogleTest
  with libc++ in the temporary directory of the job.
- The machine may also have optional libraries that the GitHub image lacks,
  such as libxml++ 2.6, and then the jobs build and run what depends on
  them too.
- The sanitizers need the address randomization off on recent kernels: the
  services start the runners under `setarch x86_64 -R`.
- Each runner is limited to its own cores, so that `nproc` gives the
  parallelism of its builds, and to its memory, and a hook deletes what
  each job built when it ends.
- The Ubuntu 22.04 jobs, the light ones, those that use containers, the
  release and publishing jobs and `perf-gate` stay on GitHub.
