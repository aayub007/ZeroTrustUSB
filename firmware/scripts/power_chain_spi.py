# ZeroTrustUSB: developed with ChatGPT assistance.
"""Scoped transaction guards for the pinned power_chain drivers; no libdeps edits."""
from pathlib import Path
Import("env")

def guarded(env, node):
    source = Path(node.srcnode().get_abspath()).read_text(encoding="utf-8")
    name = Path(node.srcnode().get_abspath()).name
    if name == "MFRC522.cpp":
        replacements = [("SPI.beginTransaction(", "power_chain_spi_lock(); SPI.beginTransaction(", 4),
                        ("SPI.endTransaction();", "SPI.endTransaction(); power_chain_spi_unlock();", 4)]
    else:
        replacements = [("hwspi._spi->begin();", "/* Shared SPI already explicitly initialized by application. */", 1),
                        ("hwspi._spi->beginTransaction(hwspi.settings);", "power_chain_spi_lock(); hwspi._spi->beginTransaction(hwspi.settings);", 1),
                        ("hwspi._spi->endTransaction();", "hwspi._spi->endTransaction(); power_chain_spi_unlock();", 1)]
    for before, after, count in replacements:
        if source.count(before) != count:
            raise RuntimeError("Review pinned shared-SPI driver: " + name + " / " + before)
        source = source.replace(before, after)
    source = 'extern "C" void power_chain_spi_lock();\nextern "C" void power_chain_spi_unlock();\n' + source
    output = Path(env.subst("$BUILD_DIR")) / "generated" / name
    output.parent.mkdir(parents=True, exist_ok=True)
    if not output.exists() or output.read_text(encoding="utf-8") != source:
        output.write_text(source, encoding="utf-8")
    return env.File(str(output))

env.AddBuildMiddleware(guarded, "*/MFRC522/src/MFRC522.cpp")
env.AddBuildMiddleware(guarded, "*/Adafruit GFX Library/Adafruit_SPITFT.cpp")
