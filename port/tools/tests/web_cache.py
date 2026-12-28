"""Run python -B port/tools/tests/web_cache.py build-pc/win64 with a configured Win64 build."""
from pathlib import Path
import subprocess
import sys
import tempfile

from cache_ownership import ROOT, definitions, game_flags


def run(build, tmp):
    unit = "network_http_buffer_downloader.cpp"
    methods = definitions("../networkinglibxbox/" + unit, """
        network_http_buffer_downloader_synchronized_get
        network_http_buffer_downloader_cache_entries network_http_buffer_downloader_find_cache_entry
        c_http_buffer_downloader::stop_cache_submit c_http_buffer_downloader::update_cache_submit
        c_http_buffer_downloader::update_cache_retrieve c_http_buffer_downloader::update
        c_http_buffer_downloader::get_download_status_from_internal_status c_http_buffer_downloader::get_data
    """)
    (tmp / "web_cache.inl").write_text("\n".join(methods), encoding="utf-8")
    rsp = tmp / "game.rsp"
    rsp.write_text(game_flags(build, unit), encoding="utf-8")
    obj, exe = tmp / "web_cache.obj", tmp / "web_cache.exe"
    subprocess.run(["clang++", "-I", ROOT / "include", "@" + str(rsp), "-I", tmp,
                    "-g0", "-O1", "-fno-lto", "-c", Path(__file__).resolve().with_suffix(".cpp"),
                    "-o", obj], cwd=build, check=True)
    subprocess.run(["clang++", "-fuse-ld=lld", obj, "-Wl,/opt:ref,/threads:1", "-o", exe],
                   cwd=tmp, check=True)
    subprocess.run([exe], cwd=tmp, timeout=5, check=True)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="web-cache-") as directory:
        run(Path(sys.argv[1]).resolve(), Path(directory))
