from __future__ import annotations

import argparse
import concurrent.futures
import hashlib
import importlib.util
import json
import os
import re
from pathlib import Path, PurePosixPath
import shutil
import signal
import subprocess
import sys
import tarfile
import tempfile
import threading
import time
import urllib.request
import wave

sys.dont_write_bytecode = True
DOWNLOAD_CANCELLED = threading.Event()


def file_sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def write_json(path: Path, value: object) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8", newline="\n", dir=path.parent,
                prefix=path.name + ".", suffix=".tmp", delete=False) as output:
            temporary = Path(output.name)
            json.dump(value, output, indent=2, ensure_ascii=False)
            output.write("\n")
            output.flush()
            os.fsync(output.fileno())
        temporary.replace(path)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)

def copy_file(source: Path, destination: Path) -> None:
    if source.resolve() == destination.resolve():
        return
    destination.parent.mkdir(parents=True, exist_ok=True)
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(dir=destination.parent, prefix=destination.name + ".",
                suffix=".tmp", delete=False) as output:
            temporary = Path(output.name)
            with source.open("rb") as input_file:
                shutil.copyfileobj(input_file, output)
        temporary.replace(destination)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)

def read_python_details(interpreter: str) -> dict:
    probe = (
        "import json,platform,struct,sys; "
        "print(json.dumps({'version':list(sys.version_info[:3]),"
        "'platform':sys.platform,'machine':platform.machine(),"
        "'bits':struct.calcsize('P')*8,'executable':sys.executable}))"
    )
    completed = subprocess.run([interpreter, "-I", "-c", probe], check=True, capture_output=True, text=True)
    details = json.loads(completed.stdout)
    if not (3, 10) <= tuple(details["version"][:2]) < (3, 14):
        raise ValueError("Select Python 3.10, 3.11, 3.12, or 3.13. Python 3.12 is the tested configuration.")
    if details["bits"] != 64 or details["machine"].lower() not in {"amd64", "x86_64"}:
        raise ValueError("This installer supports 64-bit x86 Windows and Linux.")
    if details["platform"] not in {"win32", "linux"}:
        raise ValueError("This installer currently targets Windows and Linux.")
    return details


def validate_catalogue(path: Path) -> dict:
    catalogue = json.loads(path.read_text(encoding="utf-8"))
    if catalogue.get("policy_id") != "storyland.generated_multilingual.strict.v2":
        raise ValueError("The installer requires the reviewed multilingual Storyland voice catalogue.")
    if not isinstance(catalogue.get("lines"), list) or not catalogue["lines"]:
        raise ValueError("The reviewed voice catalogue has no lines.")
    return catalogue


def read_references(values: list[str], catalogue: dict, worker_path: Path | None = None) -> dict:
    worker_path = worker_path or Path(__file__).with_name("storyland_neural_voice_worker.py")
    spec = importlib.util.spec_from_file_location("storyland_reference_validation", worker_path)
    if spec is None or spec.loader is None:
        raise ValueError("The voice program could not be opened to check recordings.")
    worker = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(worker)
    profile_ids = {line["profile_id"] for line in catalogue["lines"]}
    references = {}
    for value in values:
        binding, separator, filename = value.partition("=")
        profile_id, language_separator, language = binding.partition(":")
        if (not separator or profile_id not in profile_ids or not filename or
                not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_.-]{0,127}", profile_id) or
                (language_separator and language not in {"en", "ru"})):
            raise ValueError("Use --reference PROFILE_ID=AUDIO.WAV, or PROFILE_ID:en=AUDIO.WAV / PROFILE_ID:ru=AUDIO.WAV.")
        if binding in references:
            raise ValueError(f"The recording for {binding} was supplied more than once.")
        reference_path = Path(filename).expanduser().resolve(strict=True)
        details = worker.validate_reference_audio(reference_path, binding)
        references[binding] = {"profile_id": profile_id, "language": language if language_separator else None,
            "path": reference_path, "duration_seconds": details["duration_seconds"], "sha256": file_sha256(reference_path)}
    return references

def download_checked(record: dict, destination: Path) -> dict:
    destination.parent.mkdir(parents=True, exist_ok=True)
    if destination.is_file() and destination.stat().st_size == record["bytes"] and file_sha256(destination) == record["sha256"]:
        print(f"Verified existing {destination.name}", flush=True)
        return {"file": destination.name, "bytes": record["bytes"], "sha256": record["sha256"], "url": record["url"], "already_installed": True}
    temporary = destination.with_name(destination.name + ".part")
    written = temporary.stat().st_size if temporary.is_file() else 0
    if written > record["bytes"]:
        temporary.unlink()
        written = 0
    if written == record["bytes"]:
        if file_sha256(temporary) == record["sha256"]:
            temporary.replace(destination)
            print(f"Verified completed download {destination.name}", flush=True)
            return {"file": destination.name, "bytes": written, "sha256": record["sha256"], "url": record["url"]}
        temporary.unlink()
        written = 0
    if DOWNLOAD_CANCELLED.is_set():
        raise InterruptedError("Voice setup was cancelled.")
    headers = {"User-Agent": "Storyland-neural-voice-setup/2"}
    if written:
        headers["Range"] = f"bytes={written}-"
    request = urllib.request.Request(record["url"], headers=headers)
    digest = hashlib.sha256()
    last_progress = time.monotonic()
    progress_bytes = written
    try:
        with urllib.request.urlopen(request, timeout=30) as response:
            if written and response.status == 206:
                expected = re.fullmatch(r"bytes (\d+)-(\d+)/(\d+)", response.headers.get("Content-Range", ""))
                if expected is None or int(expected[1]) != written or int(expected[3]) != record["bytes"]:
                    raise ValueError(f"The server returned an invalid download range for {destination.name}.")
                with temporary.open("rb") as previous:
                    for chunk in iter(lambda: previous.read(1024 * 1024), b""):
                        digest.update(chunk)
                print(f"Continuing {destination.name} from {written:,} bytes", flush=True)
            else:
                written = 0
                progress_bytes = 0
            with temporary.open("ab" if written else "wb") as stream:
                while chunk := response.read(1024 * 1024):
                    if DOWNLOAD_CANCELLED.is_set():
                        raise InterruptedError("Voice setup was cancelled.")
                    written += len(chunk)
                    if written > record["bytes"]:
                        raise ValueError(f"The download is larger than expected: {destination.name}")
                    stream.write(chunk)
                    digest.update(chunk)
                    if written - progress_bytes >= 8 * 1024 * 1024 or time.monotonic() - last_progress >= 15:
                        print(f"{destination.name}: {written:,} of {record['bytes']:,} bytes", flush=True)
                        progress_bytes = written
                        last_progress = time.monotonic()
    except ValueError:
        temporary.unlink(missing_ok=True)
        raise
    if written != record["bytes"]:
        raise OSError(f"The download ended early: {destination.name}. Run setup with --resume to continue.")
    if digest.hexdigest() != record["sha256"]:
        temporary.unlink(missing_ok=True)
        raise ValueError(f"The download failed its SHA256 check: {destination.name}")
    temporary.replace(destination)
    print(f"Verified {destination.name}", flush=True)
    return {"file": destination.name, "bytes": written, "sha256": digest.hexdigest(), "url": record["url"]}

def source_relative_path(value: str) -> PurePosixPath:
    path = PurePosixPath(value)
    if (not value or path.is_absolute() or "\\" in value or ":" in value or
            any(part in {"", ".", ".."} for part in value.split("/"))):
        raise ValueError("A pinned source manifest contains an invalid relative path.")
    return path


def verify_source_tree(directory: Path, source: dict, patches: list[dict] | None = None) -> dict:
    bundled = source["bundled_source"]
    records = bundled["files"]
    if not records or len(records) != bundled["file_count"]:
        raise ValueError("The bundled source inventory is incomplete.")
    patched_hashes = {patch["path"]: patch["patched_sha256"] for patch in patches or []}
    seen = set()
    total_bytes = 0
    for record in records:
        relative = source_relative_path(record["path"])
        if relative in seen:
            raise ValueError("The bundled source inventory has duplicate paths.")
        seen.add(relative)
        target = directory.joinpath(*relative.parts)
        if not target.is_file() or not target.resolve().is_relative_to(directory.resolve()):
            raise ValueError(f"The bundled source is incomplete: {target}")
        digest = file_sha256(target)
        original = target.stat().st_size == record["bytes"] and digest == record["sha256"]
        bundled_override = record.get("bundled_override", {})
        cleaned_bundle = target.stat().st_size == bundled_override.get("bytes") and digest == bundled_override.get("sha256")
        patched = digest == patched_hashes.get(record["path"])
        if not original and not cleaned_bundle and not patched:
            raise ValueError(f"The bundled source differs from the pinned revision: {target}")
        total_bytes += target.stat().st_size
    return {"files": len(records), "bytes": total_bytes, "sha256_verified": True}

def find_bundled_source(bundle: Path, source: dict) -> Path | None:
    bundled = source.get("bundled_source")
    if bundled is None:
        return None
    relative = source_relative_path(bundled["directory"])
    candidates = [bundle.joinpath(*relative.parts)]
    if "sibling_directory" in bundled:
        sibling = source_relative_path(bundled["sibling_directory"])
        candidates.append(bundle.parent.joinpath(*sibling.parts))
    for candidate in candidates:
        if candidate.exists():
            if not candidate.is_dir():
                raise ValueError(f"The bundled source path is not a directory: {candidate}")
            verify_source_tree(candidate, source)
            return candidate
    return None


def copy_source_tree(source_directory: Path, destination: Path, source: dict) -> dict:
    verification = verify_source_tree(source_directory, source)
    if destination.resolve().is_relative_to(source_directory.resolve()):
        raise ValueError("Install the neural runtime outside its bundled source directory.")
    destination.mkdir(parents=True, exist_ok=False)
    for record in source["bundled_source"]["files"]:
        relative = source_relative_path(record["path"])
        target = destination.joinpath(*relative.parts)
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source_directory.joinpath(*relative.parts), target)
    verify_source_tree(destination, source)
    return verification


def extract_source(archive: Path, destination: Path, renamed_paths: dict | None = None) -> None:
    destination.mkdir(parents=True, exist_ok=True)
    with tarfile.open(archive, "r:gz") as package:
        for member in package.getmembers():
            parts = PurePosixPath(member.name).parts
            if len(parts) < 2:
                continue
            original = PurePosixPath(*parts[1:]).as_posix()
            relative = source_relative_path((renamed_paths or {}).get(original, original))
            target = destination.joinpath(*relative.parts)
            if member.isdir():
                target.mkdir(parents=True, exist_ok=True)
            elif member.isfile():
                target.parent.mkdir(parents=True, exist_ok=True)
                source = package.extractfile(member)
                if source is None:
                    raise ValueError("A source archive member could not be read.")
                with source, target.open("wb") as output:
                    shutil.copyfileobj(source, output)
                target.chmod(member.mode & 0o777)
            else:
                raise ValueError("The pinned source archive unexpectedly contains a link or special file.")


def restore_source_files(source_directory: Path, destination: Path, source: dict, patches: list[dict] | None) -> dict:
    verify_source_tree(source_directory, source)
    patched_hashes = {patch["path"]: patch["patched_sha256"] for patch in patches or []}
    for record in source["bundled_source"]["files"]:
        relative = source_relative_path(record["path"])
        target = destination.joinpath(*relative.parts)
        if not target.parent.resolve().is_relative_to(destination.resolve()):
            raise ValueError(f"A source folder points outside the voice installation: {target.parent}")
        if target.is_file() and file_sha256(target) in {
                record["sha256"], record.get("bundled_override", {}).get("sha256"),
                patched_hashes.get(record["path"])}:
            continue
        copy_file(source_directory.joinpath(*relative.parts), target)
        print(f"Restored {destination.name}/{relative.as_posix()}", flush=True)
    # A downloaded upstream pyproject may still refer to its original README.
    # Keep that metadata available for a repaired installation when needed.
    metadata = destination / "pyproject.toml"
    upstream_readme = source_directory / "README.md"
    if metadata.is_file() and upstream_readme.is_file() and 'README.md' in metadata.read_text(encoding="utf-8"):
        copy_file(upstream_readme, destination / "README.md")
    return verify_source_tree(destination, source, patches)


def install_source(name: str, source: dict, bundled_directory: Path | None, output: Path,
        patches: list[dict] | None = None, repair: bool = False) -> dict:
    destination = output / "vendor" / name
    if destination.is_dir():
        try:
            verification = verify_source_tree(destination, source, patches)
        except ValueError:
            if not repair:
                raise
            if bundled_directory is not None:
                verification = restore_source_files(bundled_directory, destination, source, patches)
            else:
                archive = output / "sources" / (name + ".tar.gz")
                download_checked(source, archive)
                with tempfile.TemporaryDirectory(prefix="source-repair-", dir=output) as temporary:
                    extracted = Path(temporary) / name
                    extract_source(archive, extracted, source["bundled_source"].get("renamed_paths"))
                    verification = restore_source_files(extracted, destination, source, patches)
        return {"component": name, "origin": "existing", "revision": source["revision"], "verification": verification}
    if bundled_directory is not None:
        verification = copy_source_tree(bundled_directory, destination, source)
        return {"component": name, "origin": "bundled", "revision": source["revision"], "verification": verification}
    archive = output / "sources" / (name + ".tar.gz")
    downloaded = download_checked(source, archive)
    bundled = source.get("bundled_source", {})
    extract_source(archive, destination, bundled.get("renamed_paths"))
    verification = verify_source_tree(destination, source) if bundled else {"archive_sha256_verified": True}
    return {"component": name, "origin": "download", "revision": source["revision"],
            "download": downloaded, "verification": verification}

def patch_source(directory: Path, patches: list[dict]) -> None:
    for patch in patches:
        target = directory / patch["path"]
        digest = file_sha256(target)
        if digest == patch["patched_sha256"]:
            continue
        if digest != patch["original_sha256"]:
            raise ValueError(f"The source does not match the reviewed patch input: {patch['path']}")
        text = target.read_text(encoding="utf-8")
        for replacement in patch["replacements"]:
            before, after = replacement["before"], replacement["after"]
            if text.count(before) != 1:
                raise ValueError(f"A reviewed patch does not match exactly once: {patch['path']}")
            text = text.replace(before, after, 1)
        target.write_bytes(text.encode("utf-8"))
        if file_sha256(target) != patch["patched_sha256"]:
            raise ValueError(f"The patched source failed its SHA256 check: {patch['path']}")

def venv_interpreter(output: Path, platform: str) -> Path:
    if platform == "win32":
        return output / "venv" / "Scripts" / "python.exe"
    return output / "venv" / "bin" / "python"


def run_command(arguments: list[str], environment: dict) -> None:
    options = {"creationflags": subprocess.CREATE_NEW_PROCESS_GROUP} if sys.platform == "win32" else {"start_new_session": True}
    process = subprocess.Popen(arguments, env=environment, **options)
    try:
        code = process.wait()
        if code:
            raise subprocess.CalledProcessError(code, arguments)
    except BaseException:
        if process.poll() is None:
            if sys.platform == "win32":
                subprocess.run(["taskkill", "/PID", str(process.pid), "/T", "/F"], check=False,
                    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            else:
                os.killpg(process.pid, signal.SIGTERM)
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
        raise

def install_python(output: Path, details: dict, bundle: Path, device: str = "cpu", cuda_version: str = "12.6") -> None:
    environment = {name: value for name, value in os.environ.items() if not name.startswith("PIP_")}
    environment.update({"PIP_NO_CACHE_DIR": "1", "PIP_DISABLE_PIP_VERSION_CHECK": "1", "PIP_CONFIG_FILE": os.devnull,
        "PIP_EXTRA_INDEX_URL": "", "PIP_NO_INPUT": "1", "PYTHONDONTWRITEBYTECODE": "1", "PYTHONUNBUFFERED": "1"})
    run_command([details["executable"], "-I", "-m", "venv", str(output / "venv")], environment)
    interpreter = str(venv_interpreter(output, details["platform"]))
    environment["PATH"] = str(Path(interpreter).parent) + os.pathsep + environment.get("PATH", "")
    common = [interpreter, "-I", "-m", "pip", "install", "--no-cache-dir"]
    constraints = str(bundle / "constraints.txt")
    run_command(common + ["--index-url", "https://pypi.org/simple", "--requirement", str(bundle / "requirements-build.txt"),
        "--report", str(output / "provenance/build-install.json")], environment)
    build = "cpu" if device == "cpu" else "cu" + cuda_version.replace(".", "")
    run_command(common + ["--index-url", "https://download.pytorch.org/whl/" + build, "--constraint", constraints,
        "torch==2.6.0+" + build, "torchaudio==2.6.0+" + build, "--report", str(output / "provenance/torch-install.json")], environment)
    run_command(common + ["--index-url", "https://pypi.org/simple", "--constraint", constraints,
        "--requirement", str(bundle / "requirements-runtime.txt"), "--report", str(output / "provenance/runtime-install.json")], environment)
    run_command(common + ["--no-build-isolation", "--no-deps", str(output / "vendor/perth"), str(output / "vendor/chatterbox"),
        "--report", str(output / "provenance/vendor-install.json")], environment)
    run_command([interpreter, "-I", "-m", "pip", "check"], environment)
    packages = subprocess.check_output([interpreter, "-I", "-m", "pip", "list", "--format=json"], env=environment, text=True)
    write_json(output / "provenance/installed-packages.json", json.loads(packages))

def apply_reference_bindings(output: Path, configuration: dict, references: dict) -> dict:
    profiles = configuration.setdefault("profiles", {})
    receipt = {}
    (output / "references").mkdir(exist_ok=True)
    ordered_references = sorted(references.items(), key=lambda item: item[1]["language"] is not None)
    for binding, reference in ordered_references:
        profile_id = reference["profile_id"]
        language = reference["language"]
        filename = profile_id + ("." + language if language else "") + ".wav"
        relative = Path("references") / filename
        copy_file(reference["path"], output / relative)
        profile = profiles.setdefault(profile_id, {})
        if language:
            profile.setdefault("reference_audio_by_language", {})[language] = relative.as_posix()
        else:
            profile["reference_audio"] = relative.as_posix()
            profile.pop("reference_audio_by_language", None)
        receipt[binding] = {"file": relative.as_posix(), "sha256": file_sha256(output / relative),
            "duration_seconds": reference["duration_seconds"]}
    return receipt


def create_configuration(output: Path, worker: Path, catalogue: Path, references: dict, manifest: dict,
        threads: int, device: str = "cpu") -> dict:
    copy_file(worker, output / "storyland_neural_voice_worker.py")
    copy_file(catalogue, output / "vcs_approved_voice_lines.json")
    configuration = {
        "format": "storyland_neural_voice_config", "format_version": 1,
        "code_directory": "vendor/chatterbox", "model_directory": "models/chatterbox-multilingual-v3",
        "catalogue": "vcs_approved_voice_lines.json", "profiles": {}, "device": device,
        "cpu_threads": threads, "seed": 20261109, "t3_model": "v3",
        "code_revision": manifest["sources"]["chatterbox"]["revision"],
    }
    receipt = apply_reference_bindings(output, configuration, references)
    write_json(output / "voice_config.json", configuration)
    write_json(output / "provenance/reference-audio.json", receipt)
    return configuration


def update_references(output: Path, worker: Path, catalogue: Path, references: dict) -> dict:
    configuration_path = output / "voice_config.json"
    if not configuration_path.is_file():
        raise ValueError("Install Chatterbox first, then add or change its character recordings.")
    configuration = json.loads(configuration_path.read_text(encoding="utf-8"))
    if configuration.get("format") != "storyland_neural_voice_config" or configuration.get("format_version") != 1:
        raise ValueError("The existing voice settings have an unsupported format.")
    if not references:
        raise ValueError("Choose at least one character recording to add or change.")
    receipt_path = output / "provenance/reference-audio.json"
    receipt = json.loads(receipt_path.read_text(encoding="utf-8")) if receipt_path.is_file() else {}
    receipt.update(apply_reference_bindings(output, configuration, references))
    copy_file(worker, output / "storyland_neural_voice_worker.py")
    copy_file(catalogue, output / "vcs_approved_voice_lines.json")
    configuration["catalogue"] = "vcs_approved_voice_lines.json"
    write_json(configuration_path, configuration)
    write_json(receipt_path, receipt)
    return {"status": "references_updated", "configuration": str(configuration_path),
        "updated_bindings": sorted(references), "models_downloaded": False, "model_loaded": False}

def verify_installation(output: Path, manifest: dict, worker: Path | None = None,
        catalogue: Path | None = None, test_lines: list[str] | None = None, test_output: Path | None = None) -> dict:
    configuration = json.loads((output / "voice_config.json").read_text(encoding="utf-8"))
    for key in ("model_directory", "code_directory", "catalogue"):
        if not isinstance(configuration.get(key), str) or not configuration[key]:
            raise ValueError(f"The installed voice settings have no {key}.")
    model_directory = Path(configuration["model_directory"])
    if not model_directory.is_absolute():
        model_directory = output / model_directory
    code_directory = Path(configuration["code_directory"])
    if not code_directory.is_absolute():
        code_directory = output / code_directory
    for record in manifest["models"]:
        model = model_directory / record["name"]
        if not model.is_file() or model.stat().st_size != record["bytes"] or file_sha256(model) != record["sha256"]:
            raise ValueError(f"The installed model is missing or damaged: {record['name']}. Resume setup to repair it.")
    for patch in manifest["patches"]:
        if file_sha256(code_directory / patch["path"]) != patch["patched_sha256"]:
            raise ValueError(f"The installed source patch failed verification: {patch['path']}")
    watermark = output / manifest["watermark"]["relative_checkpoint"]
    if not watermark.is_file() or file_sha256(watermark) != manifest["watermark"]["sha256"]:
        raise ValueError("The Chatterbox watermark model is missing or damaged. Resume setup to repair it.")
    interpreter = venv_interpreter(output, sys.platform)
    if not interpreter.is_file():
        raise ValueError("The voice Python environment is missing. Resume Chatterbox setup.")
    worker = worker or output / "storyland_neural_voice_worker.py"
    command = [str(interpreter), "-I", "-u", "-B", str(worker), "--config", str(output / "voice_config.json"), "--verify-only"]
    if catalogue is not None:
        command.extend(["--catalogue", str(catalogue)])
    for line in test_lines or []:
        command.extend(["--test-line", line])
    if test_output is not None:
        command.extend(["--test-output", str(test_output)])
    environment = os.environ.copy()
    environment.update({"HF_HUB_OFFLINE": "1", "TRANSFORMERS_OFFLINE": "1", "PYTHONDONTWRITEBYTECODE": "1"})
    print("Loading the local Chatterbox model and checking character recordings...", flush=True)
    result = subprocess.run(command, env=environment, check=False, capture_output=True,
        text=True, encoding="utf-8", errors="replace")
    try:
        verification = json.loads(result.stdout)
    except json.JSONDecodeError as error:
        details = result.stderr.strip()[-2400:] or "The voice program did not return a result."
        raise ValueError(f"The Chatterbox model check failed: {details}") from error
    if result.returncode or verification.get("status") != "available" or not verification.get("model_loaded"):
        raise ValueError(verification.get("message", "The Chatterbox model did not load."))
    verification.update({"status": "verified", "models_sha256_verified": True, "patches_sha256_verified": True,
        "generated_audio_cache": False})
    return verification

def pick_recording() -> str:
    try:
        import tkinter
        from tkinter import filedialog
        window = tkinter.Tk()
        window.withdraw()
        try:
            selected = filedialog.askopenfilename(title="Choose a clear speech recording", filetypes=[("WAV audio", "*.wav")])
        finally:
            window.destroy()
        if selected:
            return selected
    except (ImportError, RuntimeError):
        pass
    except Exception as error:
        print(f"The file picker is not available: {error}")
    return input("WAV file (you can drag it into this window): ").strip().strip('"')


def interactive_options(arguments: argparse.Namespace, output: Path, catalogue: dict) -> None:
    print("\nStoryland Chatterbox - English and Russian")
    print(f"Voice folder: {output}")
    configured = (output / "voice_config.json").is_file()
    if not (arguments.verify_only or arguments.update_references or arguments.dry_run or arguments.resume):
        if configured and arguments.reference:
            arguments.update_references = True
        elif configured:
            print("1. Check the installed voices\n2. Add or change a character recording\n3. Repair or change CPU / NVIDIA processing")
            choice = input("Choose 1, 2 or 3 [1]: ").strip() or "1"
            if choice == "1":
                arguments.verify_only = True
            elif choice == "2":
                arguments.update_references = True
            elif choice == "3":
                arguments.resume = True
            else:
                raise ValueError("Choose 1, 2 or 3.")
        elif (output / "provenance/setup-plan.json").is_file():
            arguments.resume = True
            print("Continuing the unfinished installation; complete model files will be verified and kept.")
    if arguments.verify_only:
        return
    if not arguments.update_references and arguments.device is None:
        existing = json.loads((output / "voice_config.json").read_text(encoding="utf-8")) if configured else {}
        default_choice = "2" if existing.get("device") == "cuda" else "1"
        choice = input(f"Processing: 1. CPU  2. NVIDIA GPU [{default_choice}]: ").strip() or default_choice
        if choice not in {"1", "2"}:
            raise ValueError("Choose CPU or NVIDIA GPU processing.")
        arguments.device = "cuda" if choice == "2" else "cpu"
    if arguments.reference:
        return
    if arguments.resume and configured:
        return
    profiles = sorted({line["profile_id"] for line in catalogue["lines"] if line.get("catalogue_status") == "included"})
    while True:
        for index, profile_id in enumerate(profiles, 1):
            name = profile_id.rsplit(".", 1)[-1].replace("_", " ").title()
            print(f"{index:2}. {name}")
        choice = input("Character number: ").strip()
        if not choice.isdigit() or not 1 <= int(choice) <= len(profiles):
            raise ValueError("Choose a character number from the list.")
        profile_id = profiles[int(choice) - 1]
        language = input("Recording use: 1. Both languages  2. English  3. Russian [1]: ").strip() or "1"
        if language not in {"1", "2", "3"}:
            raise ValueError("Choose both languages, English or Russian.")
        filename = pick_recording()
        if not filename:
            raise ValueError("No recording was selected. Setup has not changed any files.")
        suffix = "" if language == "1" else ":en" if language == "2" else ":ru"
        arguments.reference.append(profile_id + suffix + "=" + filename)
        if input("Add another recording? [y/N]: ").strip().lower() != "y":
            break


def main() -> int:
    parser = argparse.ArgumentParser(description="Install and check Storyland's local English and Russian Chatterbox voices.")
    destination = parser.add_mutually_exclusive_group()
    destination.add_argument("--output", type=Path, help="The speech/neural installation folder.")
    destination.add_argument("--storyland-executable", type=Path, help="Install beside this Storyland executable.")
    parser.add_argument("--python", default=sys.executable, help="64-bit Python 3.10 to 3.13; Python 3.12 is recommended.")
    parser.add_argument("--reference", action="append", default=[], metavar="PROFILE[:en|:ru]=AUDIO.WAV")
    parser.add_argument("--resources", type=Path, help="Folder containing runtime_manifest.json, requirements and licenses.")
    parser.add_argument("--worker", type=Path, help="Use this voice worker script.")
    parser.add_argument("--catalogue", type=Path, help="Use this reviewed dialogue list.")
    parser.add_argument("--cpu-threads", type=int, help="CPU threads, from 1 to 32; default: 4 for a new installation.")
    parser.add_argument("--device", choices=("cpu", "cuda"), help="Install CPU or NVIDIA GPU processing; default: cpu.")
    parser.add_argument("--cuda-version", choices=("11.8", "12.4", "12.6"), help="Official PyTorch CUDA wheel version for --device cuda.")
    parser.add_argument("--interactive", action="store_true", help="Choose actions and recordings without constructing a command.")
    parser.add_argument("--resume", action="store_true", help="Continue or repair an installation; verify complete model files before keeping them.")
    parser.add_argument("--test-line", action="append", default=[], metavar="LINE_ID", help="Generate this reviewed line during verification; repeat for English and Russian.")
    parser.add_argument("--test-output", type=Path, help="Save requested test WAVs here; otherwise test audio is discarded.")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--dry-run", action="store_true", help="Check inputs and print the plan without downloads or changes.")
    mode.add_argument("--verify-only", action="store_true", help="Verify files, load the local model and check the current recordings.")
    mode.add_argument("--update-references", action="store_true", help="Add or change recordings in an existing installation without downloading models.")
    arguments = parser.parse_args()
    DOWNLOAD_CANCELLED.clear()
    if arguments.cpu_threads is not None and not 1 <= arguments.cpu_threads <= 32:
        parser.error("--cpu-threads must be from 1 to 32")
    if arguments.test_output is not None and not arguments.test_line:
        parser.error("--test-output requires --test-line")
    script_directory = Path(__file__).resolve().parent
    project = next((directory for directory in (script_directory, *script_directory.parents)
                    if (directory / "STORYLAND_VERSION.txt").is_file()
                    and (directory / "vendors/chatterbox/runtime_manifest.json").is_file()), None)
    packaged_resources = script_directory / "setup_resources"
    bundle = arguments.resources
    if bundle is None:
        if packaged_resources.is_dir():
            bundle = packaged_resources
        elif project is not None:
            bundle = project / "vendors/chatterbox"
        else:
            parser.error("The voice setup files are missing. Supply --resources or extract the complete Storyland package.")
    bundle = bundle.expanduser().resolve(strict=True)
    worker = (arguments.worker or script_directory / "storyland_neural_voice_worker.py").expanduser().resolve(strict=True)
    catalogue_path = arguments.catalogue
    if catalogue_path is None:
        adjacent = script_directory / "vcs_approved_voice_lines.json"
        if adjacent.is_file():
            catalogue_path = adjacent
        elif project is not None:
            catalogue_path = project / "data/vcs_approved_voice_lines.json"
        else:
            parser.error("The reviewed dialogue list is missing. Supply --catalogue or extract the complete Storyland package.")
    catalogue_path = catalogue_path.expanduser().resolve(strict=True)
    manifest = json.loads((bundle / "runtime_manifest.json").read_text(encoding="utf-8"))
    output = arguments.output
    if output is None and arguments.storyland_executable is not None:
        executable = arguments.storyland_executable.expanduser().resolve(strict=True)
        if not executable.is_file():
            parser.error("--storyland-executable must identify the built Storyland program")
        output = executable.parent / "speech/neural"
    if output is None:
        if packaged_resources.is_dir():
            output = script_directory
        else:
            parser.error("Choose --output or --storyland-executable when running setup from the source tree.")
    output = output.expanduser().resolve()
    catalogue = validate_catalogue(catalogue_path)
    prior_plan = output / "provenance/setup-plan.json"
    if not arguments.reference and prior_plan.is_file() and not (output / "voice_config.json").is_file():
        if arguments.resume or arguments.interactive:
            previous = json.loads(prior_plan.read_text(encoding="utf-8"))
            arguments.reference = [binding + "=" + record["source"] for binding, record in previous.get("references", {}).items()
                if Path(record.get("source", "")).is_file()]
    if arguments.interactive:
        interactive_options(arguments, output, catalogue)
    if arguments.verify_only:
        verification = verify_installation(output, manifest, worker, catalogue_path, arguments.test_line, arguments.test_output)
        print(json.dumps(verification, indent=2, ensure_ascii=False))
        return 0
    references = read_references(arguments.reference, catalogue, worker)
    if arguments.update_references:
        print(json.dumps(update_references(output, worker, catalogue_path, references), indent=2, ensure_ascii=False))
        return 0
    existing_config_path = output / "voice_config.json"
    existing_config = json.loads(existing_config_path.read_text(encoding="utf-8")) if existing_config_path.is_file() else {}
    previous_plan_path = output / "provenance/setup-plan.json"
    previous_plan = json.loads(previous_plan_path.read_text(encoding="utf-8")) if previous_plan_path.is_file() else {}
    device = arguments.device or existing_config.get("device", previous_plan.get("device", "cpu"))
    if device not in {"cpu", "cuda"}:
        device = previous_plan.get("device", "cpu")
    threads = arguments.cpu_threads if arguments.cpu_threads is not None else existing_config.get("cpu_threads", previous_plan.get("cpu_threads", 4))
    if type(threads) is not int or not 1 <= threads <= 32:
        raise ValueError("The CPU thread count must be a whole number from 1 to 32.")
    cuda_version = arguments.cuda_version or previous_plan.get("cuda_version") or "12.6"
    details = read_python_details(arguments.python)
    if arguments.resume:
        if not previous_plan_path.is_file():
            raise ValueError("This folder has no earlier setup plan. Choose a new folder for installation.")
        previous = json.loads(previous_plan_path.read_text(encoding="utf-8"))
        if previous.get("model_revision") != manifest["model_revision"]:
            raise ValueError("This folder contains a different model revision. Choose a new folder.")
    if not references and not (arguments.resume and (output / "voice_config.json").is_file()):
        parser.error("Choose at least one recording with --reference, or use --interactive")
    local_sources = {name: find_bundled_source(bundle, record) for name, record in manifest["sources"].items()}
    plan = {
        "output": str(output), "python": details, "device": device, "cpu_threads": threads,
        "cuda_version": cuda_version if device == "cuda" else None,
        "model_revision": manifest["model_revision"],
        "model_download_bytes": sum(record["bytes"] for record in manifest["models"]),
        "model_files": [{key: record[key] for key in ("name", "bytes", "sha256", "url")} for record in manifest["models"]],
        "source_revisions": {name: record["revision"] for name, record in manifest["sources"].items()},
        "source_inputs": {name: {"origin": "bundled" if local_sources[name] is not None else "download",
            "directory": str(local_sources[name]) if local_sources[name] is not None else None,
            "download_bytes": 0 if local_sources[name] is not None else record["bytes"]}
            for name, record in manifest["sources"].items()},
        "references": {name: {"source": str(record["path"]), "sha256": record["sha256"]} for name, record in references.items()},
        "watermark_enabled": True, "persistent_generated_audio_cache": False,
        "configuration_paths": "relative to voice_config.json", "model_load_check": True,
    }
    if arguments.dry_run:
        print(json.dumps(plan, indent=2, ensure_ascii=False))
        return 0
    if not arguments.resume:
        for name in ("venv", "models", "vendor", "sources", "provenance", "voice_config.json"):
            if (output / name).exists():
                raise ValueError(f"This folder already contains {name}. Use --resume to repair it, --update-references to change recordings, or --verify-only to check it.")
    output.mkdir(parents=True, exist_ok=True)
    (output / "provenance").mkdir(exist_ok=True)
    write_json(previous_plan_path, plan)
    downloads = []
    source_receipts = []
    pool = concurrent.futures.ThreadPoolExecutor(max_workers=3)
    try:
        futures = {}
        for name, record in manifest["sources"].items():
            patches = manifest["patches"] if name == "chatterbox" else None
            futures[pool.submit(install_source, name, record, local_sources[name], output, patches, arguments.resume)] = "source"
        for record in manifest["models"]:
            futures[pool.submit(download_checked, record, output / "models/chatterbox-multilingual-v3" / record["name"])] = "model"
        for future in concurrent.futures.as_completed(futures):
            receipt = future.result()
            if futures[future] == "source":
                source_receipts.append(receipt)
                if "download" in receipt:
                    downloads.append(receipt["download"])
            else:
                downloads.append(receipt)
    except BaseException:
        DOWNLOAD_CANCELLED.set()
        for future in futures:
            future.cancel()
        raise
    finally:
        pool.shutdown(wait=True, cancel_futures=True)
    write_json(output / "provenance/downloads.json", downloads)
    write_json(output / "provenance/sources.json", sorted(source_receipts, key=lambda item: item["component"]))
    patch_source(output / "vendor/chatterbox", manifest["patches"])
    for filename in ("runtime_manifest.json", "local-runtime.patch", "constraints.txt", "requirements-runtime.txt", "requirements-build.txt", "LICENSE.chatterbox", "LICENSE.perth"):
        copy_file(bundle / filename, output / "provenance" / filename)
    install_python(output, details, bundle, device, cuda_version)
    if arguments.resume and (output / "voice_config.json").is_file():
        configuration = json.loads((output / "voice_config.json").read_text(encoding="utf-8"))
        configuration["device"] = device
        configuration["cpu_threads"] = threads
        configuration["code_revision"] = manifest["sources"]["chatterbox"]["revision"]
        if references:
            update_references(output, worker, catalogue_path, references)
            updated = json.loads((output / "voice_config.json").read_text(encoding="utf-8"))
            configuration["profiles"] = updated["profiles"]
        copy_file(worker, output / "storyland_neural_voice_worker.py")
        copy_file(catalogue_path, output / "vcs_approved_voice_lines.json")
        configuration["catalogue"] = "vcs_approved_voice_lines.json"
        write_json(output / "voice_config.json", configuration)
    else:
        create_configuration(output, worker, catalogue_path, references, manifest, threads, device)
    verification = verify_installation(output, manifest, worker, catalogue_path, arguments.test_line, arguments.test_output)
    write_json(output / "provenance/verification.json", verification)
    print(json.dumps({"installed": str(output), "configuration": str(output / "voice_config.json"), "verification": verification}, indent=2, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except KeyboardInterrupt:
        DOWNLOAD_CANCELLED.set()
        print("Voice setup cancelled. Run the same command with --resume to continue installation.", file=sys.stderr)
        raise SystemExit(130)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f"Chatterbox setup failed: {error}", file=sys.stderr)
        raise SystemExit(1)
