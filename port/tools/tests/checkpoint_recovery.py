"""Inject interruptions and I/O errors in the actual two-file checkpoint writer."""
from pathlib import Path
import subprocess
import tempfile

from cache_ownership import ENGINE, definitions

unit = "saved_game_files.cpp"
source = (ENGINE / unit).read_text(encoding="utf-8")
start = source.index("struct s_saved_game_async_autosave_target\n")
target = source[start:source.index("};", start) + 2]
methods = definitions(unit, """
    saved_game_files_get_slot_file_names saved_game_files_build_xbox_path
    saved_game_files_recover_pair saved_game_files_recover_slot
    saved_game_files_cleanup_slot_temps saved_game_files_write_atomic_target
""")
with tempfile.TemporaryDirectory() as directory:
    tmp = Path(directory)
    (tmp / "checkpoint_files.inl").write_text("\n".join([target, *methods]), encoding="utf-8")
    exe = tmp / "recovery.exe"
    subprocess.run(["clang++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-I", tmp,
                    Path(__file__).resolve().with_suffix(".cpp"), "-o", exe], cwd=tmp, check=True)
    subprocess.run([exe], cwd=tmp, check=True, timeout=5)
