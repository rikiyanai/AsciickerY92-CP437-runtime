#!/usr/bin/env python3
"""Validate production source bindings against a fresh server enumeration without emitting files."""
import compile_actor_visual_profiles as compiler
import dump_actor_visual_reachability as runtime


def main():
    # Recompile/run the real server owner before accepting its saved keyset.
    # Authored declarations cannot lower the required runtime coverage.
    if runtime.main(['--check']) != 0:
        raise SystemExit('server runtime enumeration is not current')
    compiler._require_deleted_legacy_owners()
    compiler._require_frozen_upstream_contract()
    server, keys = compiler._server_reachable_keys()
    compiler._server_catalog_profiles(server)
    bindings = compiler._profile_bindings(server, keys)
    for key in keys:
        compiler._profile_for_binding(key, bindings[compiler._key_sort_tuple(key)])
    print(f"Validated {len(keys)} server-derived source bindings. Gameplay remains a separate check.")


if __name__ == "__main__":
    main()
