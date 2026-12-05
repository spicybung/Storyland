from __future__ import annotations

import argparse
from array import array
import contextlib
import gc
import hashlib
import json
import math
import os
from pathlib import Path
import random
import signal
import sys
import tempfile
import wave
import zlib

sys.dont_write_bytecode = True

MAX_REQUEST_BYTES = 32768
MAX_AUDIO_SECONDS = 120
MAX_REFERENCE_BYTES = 6 * 1024 * 1024
SUPPORTED_LANGUAGES = {"en", "ru"}
MODEL_FILES = (
    "ve.pt",
    "s3gen.pt",
    "t3_mtl23ls_v3.safetensors",
    "grapheme_mtl_merged_expanded_v1.json",
    "Cangjie5_TC.json",
)
SYNTHESIS_LIMITS = {
    "cfg_weight": (0.0, 1.0),
    "temperature": (0.1, 1.0),
    "exaggeration": (0.0, 1.0),
}
CONTROL_LIMITS = {
    "rate_multiplier": (0.75, 1.30),
    "pitch_offset_semitones": (-4.0, 4.0),
    "energy": (0.05, 1.0),
    "roughness": (0.0, 1.0),
}


def resolve_path(directory: Path, value: str, label: str) -> Path:
    if not isinstance(value, str) or not value.strip():
        raise ValueError(f"The voice settings have no {label}.")
    path = Path(value).expanduser()
    return (path if path.is_absolute() else directory / path).resolve()


def validate_reference_audio(path: Path, profile_id: str) -> dict:
    if not path.is_file() or path.suffix.lower() != ".wav":
        raise ValueError(f"Choose a WAV recording for {profile_id} in Chatterbox setup.")
    if path.stat().st_size > MAX_REFERENCE_BYTES:
        raise ValueError(f"The recording for {profile_id} must be no larger than 6 MiB.")
    try:
        with wave.open(str(path), "rb") as audio:
            rate = audio.getframerate()
            frames = audio.getnframes()
            if audio.getcomptype() != "NONE" or audio.getsampwidth() != 2 or audio.getnchannels() != 1:
                raise ValueError(f"The recording for {profile_id} must be an uncompressed, mono, 16-bit WAV.")
            if not 8000 <= rate <= 96000 or not 1 <= frames / rate <= 30:
                raise ValueError(f"The recording for {profile_id} must last 1 to 30 seconds at 8 to 96 kHz.")
            pcm = audio.readframes(frames)
            if len(pcm) != frames * 2:
                raise ValueError(f"The recording for {profile_id} is incomplete. Choose another WAV file.")
    except (wave.Error, EOFError) as error:
        raise ValueError(f"The recording for {profile_id} has an invalid WAV header.") from error
    samples = array("h")
    samples.frombytes(pcm)
    if sys.byteorder != "little":
        samples.byteswap()
    peak = max(abs(value) for value in samples)
    mean_square = sum(value * value for value in samples) / len(samples)
    if peak < 16 or mean_square < 1:
        raise ValueError(f"The recording for {profile_id} is silent or too quiet. Choose clear speech.")
    return {"sample_rate": rate, "duration_seconds": frames / rate, "frames": frames}


def reference_sha256(path: Path) -> str:
    with path.open("rb") as source:
        data = source.read(MAX_REFERENCE_BYTES + 1)
    if len(data) > MAX_REFERENCE_BYTES:
        raise ValueError("The voice recording is larger than 6 MiB.")
    return hashlib.sha256(data).hexdigest()


def validate_synthesis_overrides(profile_id: str, overrides: dict) -> dict:
    if not isinstance(overrides, dict) or any(key not in SYNTHESIS_LIMITS for key in overrides):
        raise ValueError(f"The voice settings for {profile_id} can override cfg_weight, temperature or exaggeration.")
    for key, value in overrides.items():
        low, high = SYNTHESIS_LIMITS[key]
        if isinstance(value, bool) or not isinstance(value, (int, float)) or not math.isfinite(value) or not low <= value <= high:
            raise ValueError(f"The {key} setting for {profile_id} must be a number from {low} to {high}.")
    return dict(overrides)


def synthesis_parameters(profile_id: str, profile: dict, language: str, emotion: str) -> dict:
    parameters = {
        "cfg_weight": 0.0 if language == "ru" else 0.5,
        "temperature": 0.75,
        "exaggeration": {
            "neutral": 0.45,
            "urgent": 0.60,
            "angry": 0.65,
            "quiet": 0.25,
            "reassuring": 0.35,
        }[emotion],
    }
    parameters.update(validate_synthesis_overrides(profile_id, profile.get("synthesis", {})))
    return parameters


def load_configuration(path: Path, catalogue_override: Path | None = None) -> dict:
    try:
        configuration = json.loads(path.read_text(encoding="utf-8"))
    except FileNotFoundError as error:
        raise ValueError("Voice setup is incomplete. Run Chatterbox setup to install the voice settings.") from error
    if not isinstance(configuration, dict) or configuration.get("format") != "storyland_neural_voice_config" or configuration.get("format_version") != 1:
        raise ValueError("The voice settings use an unsupported format. Run Chatterbox setup again.")
    if configuration.get("t3_model", "v3") != "v3":
        raise ValueError("Storyland needs Chatterbox Multilingual V3 for these voices.")
    directory = path.parent.resolve()
    configuration["model_path"] = resolve_path(directory, configuration.get("model_directory"), "model folder")
    catalogue_path = catalogue_override or resolve_path(directory, configuration.get("catalogue"), "dialogue list")
    catalogue = json.loads(catalogue_path.read_text(encoding="utf-8"))
    if not isinstance(catalogue, dict) or catalogue.get("policy_id") != "storyland.generated_multilingual.strict.v2":
        raise ValueError("The voice generator needs Storyland's reviewed English and Russian dialogue list.")
    lines = catalogue.get("lines")
    if not isinstance(lines, list):
        raise ValueError("The dialogue list is invalid.")
    configuration["lines"] = {}
    for line in lines:
        if not isinstance(line, dict):
            raise ValueError("The dialogue list contains an invalid entry.")
        identifier = line.get("id")
        if not isinstance(identifier, str) or not identifier or identifier in configuration["lines"]:
            raise ValueError("The dialogue list has an invalid or duplicate line ID.")
        configuration["lines"][identifier] = line
    profiles = configuration.get("profiles")
    if not isinstance(profiles, dict):
        raise ValueError("The voice settings have no character recordings.")
    configuration["references"] = {}
    for identifier, profile in profiles.items():
        if not isinstance(identifier, str) or not identifier or not isinstance(profile, dict):
            raise ValueError("A character recording entry is invalid.")
        validate_synthesis_overrides(identifier, profile.get("synthesis", {}))
        references = {}
        if profile.get("reference_audio"):
            references["shared"] = resolve_path(directory, profile["reference_audio"], f"recording for {identifier}")
        by_language = profile.get("reference_audio_by_language", {})
        if not isinstance(by_language, dict) or any(language not in SUPPORTED_LANGUAGES for language in by_language):
            raise ValueError(f"Language-specific recordings for {identifier} must use en or ru.")
        for language, value in by_language.items():
            references[language] = resolve_path(directory, value, f"{language} recording for {identifier}")
        configuration["references"][identifier] = references
    if configuration.get("code_directory"):
        configuration["code_path"] = resolve_path(directory, configuration["code_directory"], "Chatterbox source folder")
    return configuration


def selected_reference(configuration: dict, profile_id: str, language: str) -> Path:
    if language not in SUPPORTED_LANGUAGES:
        raise ValueError("Choose English or Russian for this voice.")
    references = configuration["references"].get(profile_id, {})
    reference = references.get(language, references.get("shared"))
    if reference is None:
        raise ValueError(f"Choose a recording for {profile_id} in {language}, or a shared recording, in Chatterbox setup.")
    validate_reference_audio(reference, profile_id)
    return reference


def request_configuration(state: dict) -> dict:
    configuration = load_configuration(state["config_path"], state.get("catalogue_path"))
    signature = tuple(str(configuration.get(key, "")) for key in
        ("model_path", "code_path", "device", "cpu_threads", "t3_model", "code_revision"))
    if state.get("model") is not None and state.get("model_signature") != signature:
        state.pop("model", None)
        gc.collect()
    state["model_signature"] = signature
    state["configuration"] = configuration
    return configuration


def initialize_model(state: dict) -> None:
    if state.get("model") is not None:
        return
    configuration = state["configuration"]
    for name in MODEL_FILES:
        path = configuration["model_path"] / name
        if not path.is_file() or path.stat().st_size == 0:
            raise ValueError(f"The voice model is missing {name}. Run Chatterbox setup to finish the download.")
    threads = configuration.get("cpu_threads", 4)
    if type(threads) is not int or not 1 <= threads <= 32:
        raise ValueError("The CPU thread count must be a whole number from 1 to 32.")
    os.environ.update({
        "OMP_NUM_THREADS": str(threads),
        "MKL_NUM_THREADS": str(threads),
        "TOKENIZERS_PARALLELISM": "false",
        "HF_HUB_OFFLINE": "1",
        "TRANSFORMERS_OFFLINE": "1",
        "HF_HUB_DISABLE_TELEMETRY": "1",
        "PYTHONDONTWRITEBYTECODE": "1",
        "LIBROSA_CACHE_LEVEL": "0",
    })
    code = configuration.get("code_path")
    if code is not None:
        if not code.is_dir():
            raise ValueError("The Chatterbox source folder is missing. Run Chatterbox setup again.")
        source = str(code / "src" if (code / "src").is_dir() else code)
        if source not in sys.path:
            sys.path.insert(0, source)
    try:
        with contextlib.redirect_stdout(sys.stderr):
            import librosa
            import numpy
            import torch
            torch.set_num_threads(threads)
            if not state.get("thread_pools_initialized", False):
                torch.set_num_interop_threads(min(threads, 2))
                state["thread_pools_initialized"] = True
            from chatterbox.mtl_tts import ChatterboxMultilingualTTS
            requested_device = configuration.get("device", "cpu")
            if requested_device == "auto":
                requested_device = "cuda" if torch.cuda.is_available() else "cpu"
            if requested_device == "cuda":
                if not torch.cuda.is_available():
                    raise ValueError("NVIDIA GPU processing is selected, but CUDA is not available. Install the CUDA voice runtime and a compatible NVIDIA driver, or choose CPU processing.")
                probe = torch.ones((2, 2), device="cuda")
                (probe @ probe).sum().item()
                del probe
            elif requested_device == "mps":
                if not torch.backends.mps.is_available():
                    raise ValueError("Apple GPU processing is selected, but it is not available. Choose CPU processing.")
            elif requested_device != "cpu":
                raise ValueError("Choose cpu, cuda, mps or auto as the voice processing device.")
            languages = ChatterboxMultilingualTTS.get_supported_languages()
            if not SUPPORTED_LANGUAGES.issubset(languages):
                raise ValueError("This Chatterbox installation does not include English and Russian. Install the multilingual runtime.")
            model = ChatterboxMultilingualTTS.from_local(configuration["model_path"], device=requested_device, t3_model="v3")
            if getattr(model, "watermarker", None) is None:
                raise ValueError("The Chatterbox audio watermark component did not load. Run Chatterbox setup again.")
    except ModuleNotFoundError as error:
        raise ValueError(f"The voice runtime is missing {error.name}. Run Chatterbox setup with its own Python environment.") from error
    except OSError as error:
        raise ValueError(f"The voice runtime could not load a required file or library: {error}") from error
    state.update({"numpy": numpy, "torch": torch, "librosa": librosa, "model": model, "device": requested_device})


def verify_request(request: dict, configuration: dict) -> tuple[dict, Path]:
    identifier = request.get("request_id")
    if type(identifier) is not int or identifier <= 0:
        raise ValueError("A positive request ID is required.")
    line = configuration["lines"].get(request.get("line_id"))
    if line is None or line.get("catalogue_status") != "included":
        raise ValueError("This line is not in the reviewed dialogue list.")
    language = line.get("language", "en")
    if language not in SUPPORTED_LANGUAGES or request.get("language") != language:
        raise ValueError("The language does not match this dialogue line.")
    if request.get("profile_id") != line.get("profile_id"):
        raise ValueError("The character does not match this dialogue line.")
    if request.get("text") != line.get("text"):
        raise ValueError("The text does not match the reviewed dialogue line.")
    if request.get("emotion") not in {"neutral", "urgent", "angry", "quiet", "reassuring"}:
        raise ValueError("This emotion is not supported.")
    text = line.get("text")
    if not isinstance(text, str) or not text.strip() or len(text.encode("utf-8")) > 1024:
        raise ValueError("The dialogue text is empty or too long.")
    reference = selected_reference(configuration, line["profile_id"], language)
    controls = request.get("controls")
    if not isinstance(controls, dict):
        raise ValueError("The voice request is missing its voice settings.")
    for key, (low, high) in CONTROL_LIMITS.items():
        value = controls.get(key)
        if isinstance(value, bool) or not isinstance(value, (int, float)) or not math.isfinite(value) or not low <= value <= high:
            raise ValueError(f"The {key} voice setting must be a number from {low} to {high}.")
    return line, reference


def backend_version(configuration: dict) -> str:
    return "Chatterbox Multilingual V3 / " + str(configuration.get("code_revision", "local"))


def verify_runtime(request: dict, state: dict) -> dict:
    configuration = state["configuration"]
    profile_id = request.get("profile_id")
    language = request.get("language")
    if language is not None and language not in SUPPORTED_LANGUAGES:
        raise ValueError("Choose English or Russian for this voice.")
    if profile_id is not None:
        if not isinstance(profile_id, str) or not profile_id:
            raise ValueError("Choose a character before checking its voice.")
        selected_reference(configuration, profile_id, language or "en")
    else:
        if not any(configuration["references"].values()):
            raise ValueError("No character recordings are configured. Add a recording in Chatterbox setup.")
        for identifier, references in configuration["references"].items():
            for reference in set(references.values()):
                validate_reference_audio(reference, identifier)
    initialize_model(state)
    return {
        "request_id": request["request_id"],
        "status": "available",
        "pcm_bytes": 0,
        "device": state["device"],
        "sample_rate": int(state["model"].sr),
        "backend_version": backend_version(configuration),
        "languages": sorted(SUPPORTED_LANGUAGES),
        "profiles": sorted(configuration["profiles"]),
        "model_loaded": True,
        "inference_performed": False,
        "generated_audio_cache": False,
    }


def render_request(request: dict, state: dict) -> tuple[dict, bytes]:
    configuration = state["configuration"]
    line, reference = verify_request(request, configuration)
    language = line.get("language", "en")
    parameters = synthesis_parameters(line["profile_id"], configuration["profiles"][line["profile_id"]], language, request["emotion"])
    seed = configuration.get("seed", 20261109)
    if type(seed) is not int:
        raise ValueError("The voice seed must be a whole number.")
    initialize_model(state)
    numpy, torch, model = state["numpy"], state["torch"], state["model"]
    seed = (seed + zlib.crc32(line["id"].encode("utf-8"))) & 0x7fffffff
    random.seed(seed)
    numpy.random.seed(seed)
    torch.manual_seed(seed)
    if state["device"] == "cuda":
        torch.cuda.manual_seed_all(seed)
    reference_digest = reference_sha256(reference)
    try:
        with contextlib.redirect_stdout(sys.stderr), torch.inference_mode():
            generated = model.generate(
                line["text"], language_id=language, audio_prompt_path=str(reference),
                exaggeration=parameters["exaggeration"], cfg_weight=parameters["cfg_weight"],
                temperature=parameters["temperature"], repetition_penalty=1.4, min_p=0.05, top_p=0.95,
            )
        samples = generated.detach().cpu().numpy()
        if samples.ndim == 2 and samples.shape[0] == 1:
            samples = samples[0]
        if samples.ndim != 1:
            raise ValueError("The voice generator returned audio with an unexpected channel layout.")
    finally:
        model.conds = None
    if reference_sha256(reference) != reference_digest:
        raise ValueError("The character recording changed during voice generation. Play the line again.")
    rate = int(model.sr)
    if not 8000 <= rate <= 48000 or samples.size == 0 or samples.size > rate * MAX_AUDIO_SECONDS:
        raise ValueError("The voice generator returned an invalid audio length or sample rate.")
    if not numpy.isfinite(samples).all():
        raise ValueError("The voice generator returned invalid audio samples.")
    controls = request["controls"]
    pitch_applied = abs(controls["pitch_offset_semitones"]) > 0.0001
    rate_applied = abs(controls["rate_multiplier"] - 1.0) > 0.0001
    with contextlib.redirect_stdout(sys.stderr):
        if pitch_applied:
            samples = state["librosa"].effects.pitch_shift(samples, sr=rate, n_steps=controls["pitch_offset_semitones"])
        if rate_applied:
            samples = state["librosa"].effects.time_stretch(samples, rate=controls["rate_multiplier"])
    if samples.size == 0 or samples.size > rate * MAX_AUDIO_SECONDS or not numpy.isfinite(samples).all():
        raise ValueError("The adjusted voice audio is invalid or longer than two minutes.")
    peak = float(numpy.max(numpy.abs(samples)))
    if peak < 0.0001:
        raise ValueError("The voice generator returned silent audio.")
    gain = min(controls["energy"], 0.98 / peak)
    pcm = numpy.rint(numpy.clip(samples * gain, -1.0, 1.0) * 32767.0).astype("<i2").tobytes()
    response = {
        "request_id": request["request_id"], "status": "ready", "sample_rate": rate,
        "sample_count": int(samples.size), "pcm_bytes": len(pcm),
        "voice_id": "chatterbox:" + line["profile_id"], "backend_version": backend_version(configuration),
        "watermark": "default_perth", "device": state["device"], "seed": seed,
        "exaggeration": parameters["exaggeration"], "cfg_weight": parameters["cfg_weight"],
        "temperature": parameters["temperature"], "reference_sha256": reference_digest,
        "pitch_shift_applied": pitch_applied, "rate_shift_applied": rate_applied,
        "energy_applied": True, "roughness_applied": False,
        "watermark_applied_before_effects": True, "watermark_verified_after_effects": False,
    }
    return response, pcm


def handle_request(request: dict, state: dict) -> tuple[dict, bytes]:
    if not isinstance(request, dict) or type(request.get("request_id")) is not int or request["request_id"] <= 0:
        raise ValueError("The voice request needs a positive request ID.")
    request_configuration(state)
    operation = request.get("operation", "synthesize")
    if operation == "verify":
        return verify_runtime(request, state), b""
    if operation != "synthesize":
        raise ValueError("The voice request uses an unsupported operation.")
    return render_request(request, state)


def send_response(response: dict, pcm: bytes = b"") -> None:
    header = json.dumps(response, ensure_ascii=False, separators=(",", ":")).encode("utf-8") + b"\n"
    if len(header) > 16384:
        raise ValueError("The voice response header is too long.")
    sys.stdout.buffer.write(header)
    if pcm:
        sys.stdout.buffer.write(pcm)
    sys.stdout.buffer.flush()


def error_response(request_id: int, error: Exception) -> dict:
    message = str(error).strip() or type(error).__name__
    if isinstance(error, MemoryError) or "out of memory" in message.lower():
        message = "There is not enough memory to load or run Chatterbox. Close other applications, or choose a device with more memory."
    return {"request_id": request_id, "status": "error", "message": message[:2400], "pcm_bytes": 0}


def check_or_render(arguments: argparse.Namespace, state: dict) -> int:
    try:
        response, _ = handle_request({"request_id": 1, "operation": "verify"}, state)
        results = []
        for index, identifier in enumerate(arguments.test_line, 2):
            line = state["configuration"]["lines"].get(identifier)
            if line is None:
                raise ValueError(f"No dialogue line has the ID {identifier}.")
            request = {
                "request_id": index, "line_id": identifier, "profile_id": line["profile_id"],
                "language": line.get("language", "en"), "text": line["text"],
                "emotion": line.get("emotion", "neutral"),
                "controls": {"rate_multiplier": 1.0, "pitch_offset_semitones": 0.0, "energy": 0.9, "roughness": 0.0},
            }
            result, pcm = handle_request(request, state)
            if arguments.test_output is not None:
                arguments.test_output.mkdir(parents=True, exist_ok=True)
                filename = "".join(character if character.isalnum() or character in ".-_" else "_" for character in identifier) + ".wav"
                output = arguments.test_output / filename
                with wave.open(str(output), "wb") as audio:
                    audio.setnchannels(1)
                    audio.setsampwidth(2)
                    audio.setframerate(result["sample_rate"])
                    audio.writeframes(pcm)
                result["output"] = str(output.resolve())
            results.append(result)
        response["inference_performed"] = bool(results)
        response["synthesis_tests"] = results
        print(json.dumps(response, ensure_ascii=False, indent=2))
        return 0
    except Exception as error:
        print(json.dumps(error_response(1, error), ensure_ascii=False, indent=2))
        return 1


def stop_worker(signum, frame) -> None:
    raise KeyboardInterrupt


def main() -> int:
    parser = argparse.ArgumentParser(description="Generate Storyland's reviewed English and Russian dialogue with local Chatterbox models.")
    parser.add_argument("--config", type=Path, required=True)
    parser.add_argument("--catalogue", type=Path, help="Use the current Storyland dialogue list instead of the copy in the runtime.")
    parser.add_argument("--verify-only", action="store_true", help="Load the model and check recordings without generating speech.")
    parser.add_argument("--test-line", action="append", default=[], metavar="LINE_ID", help="Generate a reviewed line to check synthesis.")
    parser.add_argument("--test-output", type=Path, help="Explicit destination for test WAV files; otherwise test audio is discarded.")
    arguments = parser.parse_args()
    if arguments.test_output is not None and not arguments.test_line:
        parser.error("--test-output requires --test-line")
    state = {"config_path": arguments.config.expanduser().resolve(),
             "catalogue_path": arguments.catalogue.expanduser().resolve() if arguments.catalogue else None}
    signal.signal(signal.SIGTERM, stop_worker)
    with tempfile.TemporaryDirectory(prefix="storyland_voice_work_") as temporary:
        os.environ["NUMBA_CACHE_DIR"] = str(Path(temporary) / "numba")
        os.environ["LIBROSA_CACHE_DIR"] = str(Path(temporary) / "librosa")
        if arguments.verify_only or arguments.test_line:
            return check_or_render(arguments, state)
        while True:
            raw = sys.stdin.buffer.readline(MAX_REQUEST_BYTES + 1)
            if not raw:
                return 0
            if len(raw) > MAX_REQUEST_BYTES or not raw.endswith(b"\n"):
                send_response(error_response(0, ValueError("The voice request is too long or incomplete.")))
                return 1
            request_id = 0
            try:
                request = json.loads(raw.decode("utf-8", errors="strict"))
                if isinstance(request, dict) and type(request.get("request_id")) is int:
                    request_id = request["request_id"]
                response, pcm = handle_request(request, state)
            except Exception as error:
                response, pcm = error_response(request_id, error), b""
            send_response(response, pcm)


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except KeyboardInterrupt:
        raise SystemExit(130)
    except BrokenPipeError:
        raise SystemExit(0)
