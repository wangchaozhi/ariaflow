#!/usr/bin/env python3
"""
Make a macOS AriaFlow.app bundle 100% self-contained, verified, and signed:
1. Prune unused Qt SQL/TLS plugins and orphaned optional plugins (e.g., Qt3D/Pdf/VirtualKeyboard
   copied by Homebrew's macdeployqt when their frameworks are not bundled).
2. Bundle aria2c into Contents/Resources/bin/aria2c with proper LC_RPATH.
3. Recursively relocate every non-system Mach-O dependency (Homebrew / /usr/local /
   unresolved @loader_path & @rpath) into Contents/Frameworks/.
4. Normalize all inter-dylib references inside Contents/Frameworks/*.dylib to
   @loader_path/<name> so BOTH Contents/MacOS/AriaFlow and Contents/Resources/bin/aria2c
   share bundled libraries (e.g., libssl/libcrypto) without dyld failures.
5. Normalize framework LC_ID_DYLIB to @rpath/<Name>.framework/... and strip host LC_RPATHs.
6. Strictly verify EVERY load command on EVERY Mach-O file inside the bundle.
7. Perform inside-out codesigning and verify signatures on both app and aria2c.
"""

import os
import shutil
import stat
import subprocess
import sys
from collections import deque

MACHO_MAGICS = {
    b"\xfe\xed\xfa\xce",
    b"\xce\xfa\xed\xfe",
    b"\xfe\xed\xfa\xcf",
    b"\xcf\xfa\xed\xfe",
    b"\xca\xfe\xba\xbe",
    b"\xbe\xba\xfe\xca",
}

NON_SYSTEM_PREFIXES = ("/opt/homebrew/", "/usr/local/")
SYSTEM_PREFIXES = ("/usr/lib/", "/System/Library/")

HOST_SEARCH_DIRS = [
    "/opt/homebrew/lib",
    "/usr/local/lib",
]


def run(cmd):
    subprocess.run(cmd, check=True)


def make_writable(path):
    st = os.stat(path)
    os.chmod(path, st.st_mode | stat.S_IWUSR)


def is_macho(path):
    if not os.path.isfile(path) or os.path.islink(path):
        return False
    try:
        with open(path, "rb") as f:
            return f.read(4) in MACHO_MAGICS
    except OSError:
        return False


def otool_id(binary):
    out = subprocess.check_output(["otool", "-D", binary], text=True)
    lines = [line.strip() for line in out.splitlines()[1:] if line.strip()]
    return lines[0] if lines else None


def otool_deps(binary):
    """Return actual LC_LOAD_DYLIB dependencies (excluding the binary's own LC_ID_DYLIB)."""
    own_id = otool_id(binary)
    out = subprocess.check_output(["otool", "-L", binary], text=True)
    deps = []
    skipped_self = False
    for line in out.splitlines()[1:]:
        line = line.strip()
        if not line:
            continue
        dep = line.split(" (", 1)[0]
        if not skipped_self and own_id and dep == own_id:
            skipped_self = True
            continue
        deps.append(dep)
    return deps


def otool_rpaths(binary):
    out = subprocess.check_output(["otool", "-l", binary], text=True)
    rpaths = []
    lines = out.splitlines()
    for i, line in enumerate(lines):
        if line.strip() == "cmd LC_RPATH":
            for j in range(i + 1, min(i + 6, len(lines))):
                s = lines[j].strip()
                if s.startswith("path "):
                    rpaths.append(s[5:].split(" (offset", 1)[0].strip())
                    break
    return rpaths


def is_non_system(dep):
    return dep.startswith(NON_SYSTEM_PREFIXES)


def is_system(dep):
    return dep.startswith(SYSTEM_PREFIXES)


def find_host_lib(lib_name, orig_dir=None):
    candidates = []
    if orig_dir and orig_dir.startswith(NON_SYSTEM_PREFIXES):
        candidates.append(os.path.join(orig_dir, lib_name))
    for d in HOST_SEARCH_DIRS:
        candidates.append(os.path.join(d, lib_name))
    for c in candidates:
        if os.path.exists(c):
            return c
    for prefix in ("/opt/homebrew/opt", "/usr/local/opt"):
        if os.path.isdir(prefix):
            for pkg in os.listdir(prefix):
                c = os.path.join(prefix, pkg, "lib", lib_name)
                if os.path.exists(c):
                    return c
    return None


def walk_machos(root):
    machos = []
    for dirpath, _, filenames in os.walk(root):
        for fn in sorted(filenames):
            p = os.path.join(dirpath, fn)
            if is_macho(p):
                machos.append(p)
    return machos


def rel_prefix_to_frameworks(binary_path, app_path):
    fw_dir = os.path.join(app_path, "Contents", "Frameworks")
    rel = os.path.relpath(fw_dir, os.path.dirname(binary_path))
    if rel == ".":
        return "@loader_path"
    return f"@loader_path/{rel}"


def resolve_dep_path(binary_path, dep, exec_path, rpaths):
    if is_system(dep):
        return dep
    if dep.startswith("@loader_path/"):
        return os.path.normpath(os.path.join(os.path.dirname(binary_path), dep[len("@loader_path/"):]))
    if dep.startswith("@executable_path/"):
        return os.path.normpath(os.path.join(os.path.dirname(exec_path), dep[len("@executable_path/"):]))
    if dep.startswith("@rpath/"):
        sub = dep[len("@rpath/"):]
        for rp in rpaths:
            if rp.startswith("@loader_path"):
                base = os.path.normpath(os.path.join(os.path.dirname(binary_path), rp[len("@loader_path"):].lstrip("/")))
            elif rp.startswith("@executable_path"):
                base = os.path.normpath(os.path.join(os.path.dirname(exec_path), rp[len("@executable_path"):].lstrip("/")))
            else:
                base = rp
            cand = os.path.normpath(os.path.join(base, sub))
            if os.path.exists(cand):
                return cand
        return None
    return dep


def main():
    if len(sys.argv) < 3:
        print(f"Usage: {sys.argv[0]} <AriaFlow.app> <aria2c_path> [codesign_identity]", file=sys.stderr)
        sys.exit(2)

    app_path = os.path.abspath(sys.argv[1])
    aria2_src = os.path.abspath(sys.argv[2])
    sign_identity = sys.argv[3] if len(sys.argv) >= 4 and sys.argv[3] else "-"

    macos_bin = os.path.join(app_path, "Contents", "MacOS", "AriaFlow")
    fw_dir = os.path.join(app_path, "Contents", "Frameworks")
    plugins_dir = os.path.join(app_path, "Contents", "PlugIns")
    aria2_dst = os.path.join(app_path, "Contents", "Resources", "bin", "aria2c")

    if not os.path.isfile(macos_bin):
        raise RuntimeError(f"Main binary not found: {macos_bin}")
    if not os.path.isfile(aria2_src):
        raise RuntimeError(f"aria2c binary not found: {aria2_src}")

    os.makedirs(fw_dir, exist_ok=True)
    os.makedirs(os.path.dirname(aria2_dst), exist_ok=True)

    # 1. Prune unused Qt plugins that link unavailable external libraries or undeployed Qt modules
    sqldrivers_dir = os.path.join(plugins_dir, "sqldrivers")
    if os.path.isdir(sqldrivers_dir):
        for fn in os.listdir(sqldrivers_dir):
            if fn.endswith(".dylib") and fn != "libqsqlite.dylib":
                os.remove(os.path.join(sqldrivers_dir, fn))
                print(f"Pruned unused sqldriver: {fn}")

    tls_dir = os.path.join(plugins_dir, "tls")
    if os.path.isdir(tls_dir):
        for fn in os.listdir(tls_dir):
            if "openssl" in fn.lower():
                os.remove(os.path.join(tls_dir, fn))
                print(f"Pruned unused macOS TLS plugin: {fn}")

    # Prune optional plugins in Contents/PlugIns/{quick,platforminputcontexts,imageformats} whose Qt frameworks aren't bundled
    for optional_subdir in ("quick", "platforminputcontexts", "imageformats"):
        subdir_path = os.path.join(plugins_dir, optional_subdir)
        if not os.path.isdir(subdir_path):
            continue
        for fn in sorted(os.listdir(subdir_path)):
            p = os.path.join(subdir_path, fn)
            if not is_macho(p):
                continue
            missing_qt_fw = False
            for dep in otool_deps(p):
                if ".framework/" in dep and dep.startswith("@rpath/"):
                    fw_rel = dep[len("@rpath/"):]
                    if not os.path.exists(os.path.join(fw_dir, fw_rel)):
                        missing_qt_fw = True
                        break
            if missing_qt_fw:
                os.remove(p)
                print(f"Pruned unused optional plugin: {optional_subdir}/{fn}")

    # Remove any dangling symlinks left behind (e.g. QML module symlinks to pruned optional plugins)
    for dirpath, _, filenames in os.walk(app_path):
        for fn in filenames:
            full = os.path.join(dirpath, fn)
            if os.path.islink(full) and not os.path.exists(full):
                os.unlink(full)
                print(f"Removed dangling symlink: {os.path.relpath(full, app_path)}")

    if not os.path.isfile(os.path.join(sqldrivers_dir, "libqsqlite.dylib")):
        raise RuntimeError("Required Qt SQLite driver (libqsqlite.dylib) missing in bundle!")

    # 2. Bundle aria2c and up-to-date Mozilla CA certificate bundle
    shutil.copy2(os.path.realpath(aria2_src), aria2_dst)
    os.chmod(aria2_dst, 0o755)
    aria2_rpaths = otool_rpaths(aria2_dst)
    if "@executable_path/../../Frameworks" not in aria2_rpaths:
        run(["install_name_tool", "-add_rpath", "@executable_path/../../Frameworks", aria2_dst])

    ca_candidates = [
        "/opt/homebrew/etc/ca-certificates/cert.pem",
        "/usr/local/etc/ca-certificates/cert.pem",
        "/etc/ssl/cert.pem",
    ]
    ca_dst = os.path.join(app_path, "Contents", "Resources", "cacert.pem")
    for ca_src in ca_candidates:
        if os.path.isfile(ca_src):
            shutil.copy2(os.path.realpath(ca_src), ca_dst)
            print(f"Bundled CA certificates from {ca_src}")
            break

    # 3. Relocate ALL non-system dependencies & normalize install IDs / inter-dylib refs
    processed = set()
    queue = deque()
    for m in walk_machos(app_path):
        queue.append((m, None))

    while queue:
        target, orig_dir = queue.popleft()
        real_target = os.path.abspath(target)
        if real_target in processed:
            continue
        processed.add(real_target)

        in_frameworks_dylib = (
            os.path.dirname(real_target) == os.path.abspath(fw_dir)
            and real_target.endswith(".dylib")
        )
        ref_prefix = rel_prefix_to_frameworks(real_target, app_path)

        # Normalize install ID for bundled dylibs and Qt frameworks
        own_id = otool_id(real_target)
        if in_frameworks_dylib:
            expected_id = f"@loader_path/{os.path.basename(real_target)}"
            if own_id != expected_id:
                make_writable(real_target)
                run(["install_name_tool", "-id", expected_id, real_target])
        elif ".framework/" in real_target and real_target.startswith(os.path.abspath(fw_dir) + os.sep):
            rel_fw = os.path.relpath(real_target, fw_dir)
            expected_id = f"@rpath/{rel_fw}"
            if own_id and (is_non_system(own_id) or own_id != expected_id):
                make_writable(real_target)
                run(["install_name_tool", "-id", expected_id, real_target])

        deps = otool_deps(real_target)
        changes = []

        for dep in deps:
            if is_system(dep):
                continue

            # Rewrite any host-path Qt framework references to @rpath/<Name>.framework/...
            if ".framework/" in dep:
                if is_non_system(dep):
                    idx = dep.find(".framework/")
                    fw_start = dep.rfind("/", 0, idx) + 1
                    fw_rel = dep[fw_start:]
                    if os.path.exists(os.path.join(fw_dir, fw_rel)):
                        changes.append((dep, f"@rpath/{fw_rel}"))
                continue

            lib_name = os.path.basename(dep)
            dst_path = os.path.join(fw_dir, lib_name)

            if os.path.abspath(real_target) == os.path.abspath(dst_path):
                continue

            src_path = None
            need_rewrite = False

            if is_non_system(dep):
                src_path = dep
                need_rewrite = True
            elif dep.startswith("@executable_path/../Frameworks/") and in_frameworks_dylib and lib_name.endswith(".dylib"):
                # Normalize macdeployqt's @executable_path/../Frameworks/foo.dylib -> @loader_path/foo.dylib
                # so aria2c (Contents/Resources/bin/) and AriaFlow (Contents/MacOS/) share the dylibs seamlessly.
                if os.path.exists(dst_path):
                    need_rewrite = True
                else:
                    src_path = find_host_lib(lib_name, orig_dir)
                    need_rewrite = src_path is not None
            elif dep.startswith("@loader_path/") and lib_name.endswith(".dylib"):
                resolved_local = os.path.normpath(os.path.join(os.path.dirname(real_target), dep[len("@loader_path/"):]))
                if not os.path.exists(resolved_local):
                    src_path = find_host_lib(lib_name, orig_dir)
                    need_rewrite = src_path is not None
            elif dep.startswith("@rpath/") and lib_name.endswith(".dylib"):
                if os.path.exists(dst_path):
                    if in_frameworks_dylib or real_target == os.path.abspath(aria2_dst):
                        need_rewrite = True
                else:
                    src_path = find_host_lib(lib_name, orig_dir)
                    need_rewrite = src_path is not None

            if not need_rewrite:
                continue

            if not os.path.exists(dst_path):
                if not src_path or not os.path.exists(src_path):
                    raise RuntimeError(f"Could not locate dependency '{dep}' required by {real_target}")
                real_src = os.path.realpath(src_path)
                shutil.copy2(real_src, dst_path)
                make_writable(dst_path)
                run(["install_name_tool", "-id", f"@loader_path/{lib_name}", dst_path])
                queue.append((dst_path, os.path.dirname(real_src)))

            new_ref = f"{ref_prefix}/{lib_name}"
            if dep != new_ref:
                changes.append((dep, new_ref))

        if changes:
            make_writable(real_target)
            cmd = ["install_name_tool"]
            for old_ref, new_ref in changes:
                cmd.extend(["-change", old_ref, new_ref])
            cmd.append(real_target)
            run(cmd)

        # Strip host build-machine LC_RPATHs
        for rp in otool_rpaths(real_target):
            if rp.startswith(("/opt/homebrew", "/usr/local", "/Users/", "/private/")):
                make_writable(real_target)
                run(["install_name_tool", "-delete_rpath", rp, real_target])

    # 4. Strict verification across EVERY Mach-O file in the bundle
    all_machos = walk_machos(app_path)
    errors = []

    # Verify transitive closure loaded by aria2c with aria2c as @executable_path
    aria2_closure = set()
    aria2_q = deque([os.path.abspath(aria2_dst)])
    while aria2_q:
        cur = aria2_q.popleft()
        if cur in aria2_closure:
            continue
        aria2_closure.add(cur)
        rpaths = list(dict.fromkeys(otool_rpaths(cur) + otool_rpaths(aria2_dst)))
        for dep in otool_deps(cur):
            if is_system(dep):
                continue
            resolved = resolve_dep_path(cur, dep, aria2_dst, rpaths)
            if not resolved or not os.path.exists(resolved) or not os.path.abspath(resolved).startswith(app_path + os.sep):
                errors.append(f"[aria2c closure] {cur} -> {dep} (resolved={resolved})")
            elif os.path.abspath(resolved) != cur:
                aria2_q.append(os.path.abspath(resolved))

    main_rpaths = otool_rpaths(macos_bin)
    for m in all_machos:
        exec_for_m = aria2_dst if os.path.abspath(m) == os.path.abspath(aria2_dst) else macos_bin
        base_rpaths = otool_rpaths(aria2_dst) if exec_for_m == aria2_dst else main_rpaths
        effective_rpaths = list(dict.fromkeys(otool_rpaths(m) + base_rpaths))

        own_id = otool_id(m)
        if own_id and is_non_system(own_id):
            errors.append(f"[host install_id] {m} -> {own_id}")

        for dep in otool_deps(m):
            if is_system(dep):
                continue
            if is_non_system(dep):
                errors.append(f"[host path leak] {m} -> {dep}")
                continue
            resolved = resolve_dep_path(m, dep, exec_for_m, effective_rpaths)
            if not resolved or not os.path.exists(resolved) or not os.path.abspath(resolved).startswith(app_path + os.sep):
                errors.append(f"[unresolved dep] {m} -> {dep} (resolved={resolved})")

    if errors:
        print("FATAL: Bundle dependency verification failed:", file=sys.stderr)
        for e in errors:
            print(f"  - {e}", file=sys.stderr)
        sys.exit(1)

    print(f"Verified {len(all_machos)} Mach-O files (including {len(aria2_closure)} in aria2c closure): ZERO external/missing dependencies.")

    # 5. Inside-out codesigning
    frameworks = []
    for entry in sorted(os.listdir(fw_dir)):
        p = os.path.join(fw_dir, entry)
        if entry.endswith(".framework") and os.path.isdir(p):
            frameworks.append(p)

    standalone_machos = [
        os.path.abspath(m)
        for m in all_machos
        if os.path.abspath(m) != os.path.abspath(macos_bin) and ".framework/" not in os.path.abspath(m)
    ]

    for item in standalone_machos:
        run(["codesign", "--force", "--sign", sign_identity, item])

    for fw in frameworks:
        run(["codesign", "--force", "--sign", sign_identity, fw])

    run(["codesign", "--force", "--sign", sign_identity, app_path])

    # 6. Verify signatures strictly
    run(["codesign", "--verify", "--verbose=2", aria2_dst])
    run(["codesign", "--verify", "--deep", "--strict", "--verbose=2", app_path])
    print(f"Inside-out codesign verified cleanly (identity={sign_identity}).")


if __name__ == "__main__":
    main()
