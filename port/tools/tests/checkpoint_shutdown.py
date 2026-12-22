"""Exercise the campaign autosave completion flags with deterministic worker ordering."""
from pathlib import Path
import subprocess
import tempfile

from cache_ownership import ENGINE, definitions

unit = "saved_game_files.cpp"
source = (ENGINE / unit).read_text(encoding="utf-8")
start = source.index("struct s_saved_game_async_autosave_state\n")
state = source[start:source.index("static bool saved_game_files_is_async_autosave_busy", start)]
methods = definitions(unit, """
    saved_game_files_is_async_autosave_busy_for_controller saved_game_files_commit_async_autosave_callback
    saved_game_files_wait_for_async_autosave saved_game_files_prepare_async_autosave
    saved_game_files_cancel_async_autosave saved_game_files_start_async_autosave_commit
    saved_game_files_is_async_autosave_commit_done saved_game_files_finish_async_autosave
""")
with tempfile.TemporaryDirectory() as directory:
    tmp = Path(directory)
    (tmp / "autosave.inl").write_text("\n".join([
        state, *definitions("game_state.cpp", "game_state_drain_prepared_checkpoint"), *methods
    ]), encoding="utf-8")
    exe = tmp / "shutdown.exe"
    subprocess.run(["clang++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-I", tmp,
                    Path(__file__).resolve().with_suffix(".cpp"), "-o", exe], cwd=tmp, check=True)
    subprocess.run([exe], cwd=tmp, timeout=5, check=True)
