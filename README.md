[![Build Status](https://github.com/pqrs-org/cpp-json/workflows/CI/badge.svg)](https://github.com/pqrs-org/cpp-json/actions)
[![License](https://img.shields.io/badge/license-Boost%20Software%20License-blue.svg)](https://github.com/pqrs-org/cpp-json/blob/main/LICENSE.md)

# cpp-json

A utility for `nlohmann::json`.

## Requirements

cpp-json depends the following classes.

- [json](https://github.com/nlohmann/json)
- [pqrs::string](https://github.com/pqrs-org/cpp-string)

## Install

Copy `include/pqrs` and `vendor/vendor/include` directories into your include directory.

## Refreshing vendored dependencies

The example and tests use the files checked into `vendor/vendor/`.
Run the following command from the repository root.

```shell
make -C vendor update
```
