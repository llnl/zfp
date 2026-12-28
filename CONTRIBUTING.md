Contributing
============

The zfp project uses the
[Gitflow](https://nvie.com/posts/a-successful-git-branching-model/)
development model.  Releasable features and other changes are made to the
`develop` branch; the `master` branch is updated with each release and
reflects the most recent official release of zfp.  See the
[Releases Page](https://github.com/llnl/zfp/releases) for a history
of releases.

External contributions should be made as pull requests targeting the `develop`
branch.  Although this branch is under continuous development, it should be
robust enough to pass all regression tests.  For nontrivial contributions that
are not yet production ready or that lack tests, please
[contact us](mailto:zfp@llnl.gov) to have a separate receiving branch created.

We strongly encourage contributions to include one or more tests that exercise
the contributed code.  Towards that end, the zfp project relies on the
following testing frameworks:

- C: [CMocka](https://cmocka.org)
- C++: [GoogleTest](https://github.com/google/googletest)
- Python: [unittest](https://docs.python.org/3/library/unittest.html)

Example tests can be found in the `tests` directory.  For questions on how
to write and incorporate tests, please [contact us](mailto:zfp@llnl.gov).
