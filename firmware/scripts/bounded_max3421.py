# ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
"""Generate bounded MAX3421E startup with diagnostics; never edit libdeps."""
from pathlib import Path
Import("env")

def bounded_hcd(env, node):
    original = Path(node.srcnode().get_abspath())
    source = original.read_text(encoding="utf-8")
    old = """  while( !(reg_read(rhport, USBIRQ_ADDR, false) & USBIRQ_OSCOK_IRQ) ) {
    // wait for oscillator to stabilize
  }"""
    new = """  ztusb_max3421_init_stage(3, 0);
  uint32_t const oscillator_start = tusb_time_millis_api();
  uint8_t oscillator_irq;
  while( !((oscillator_irq = reg_read(rhport, USBIRQ_ADDR, false)) & USBIRQ_OSCOK_IRQ) ) {
    if (tusb_time_millis_api() - oscillator_start >= 100) {
      ztusb_max3421_init_stage(4, oscillator_irq);
      ztusb_max3421_init_stage(9, reg_read(rhport, PINCTL_ADDR, false));
      ztusb_max3421_init_stage(10, reg_read(rhport, REVISION_ADDR, false));
      ztusb_max3421_init_stage(11, reg_read(rhport, USBCTL_ADDR, false));
      return false; // missing/broken oscillator must not hang Wi-Fi startup
    }
  }"""
    if source.count(old) != 1:
        raise RuntimeError("MAX3421 HCD changed: review oscillator timeout patch")
    patched = source.replace(old, new)
    replacements = [
        # Backport TinyUSB's MAX3421E reset-hold fix. The old back-to-back
        # CHIPRES writes can miss the oscillator's ready transition. Two timer
        # ticks ensure at least 1 ms hold despite millisecond quantization.
        ("  reg_write(rhport, USBCTL_ADDR, USBCTL_CHIPRES, false);\n"
         "  reg_write(rhport, USBCTL_ADDR, 0, false);",
         "  reg_write(rhport, USBCTL_ADDR, USBCTL_CHIPRES, false);\n"
         "  ztusb_max3421_init_stage(7, reg_read(rhport, USBCTL_ADDR, false));\n"
         "  ztusb_max3421_init_stage(6, 2);\n"
         "  uint32_t const reset_held_since = tusb_time_millis_api();\n"
         "  while (tusb_time_millis_api() - reset_held_since < 2u) {}\n"
         "  reg_write(rhport, USBCTL_ADDR, 0, false);\n"
         "  ztusb_max3421_init_stage(8, reg_read(rhport, USBCTL_ADDR, false));"),
        ("bool hcd_init(uint8_t rhport, const tusb_rhport_init_t* rh_init) {",
         "extern void ztusb_max3421_init_stage(uint8_t stage, uint8_t value);\n"
         "bool hcd_init(uint8_t rhport, const tusb_rhport_init_t* rh_init) {\n"
         "  ztusb_max3421_init_stage(1, 0);"),
        ("  TU_LOG2_HEX(revision);", "  TU_LOG2_HEX(revision);\n  ztusb_max3421_init_stage(2, revision);"),
        ("  reg_write(rhport, CPUCTL_ADDR, _tuh_cfg.cpuctl | CPUCTL_IE, false);",
         "  reg_write(rhport, CPUCTL_ADDR, _tuh_cfg.cpuctl | CPUCTL_IE, false);\n"
         "  ztusb_max3421_init_stage(5, 0);")
    ]
    for before, after in replacements:
        if patched.count(before) != 1:
            raise RuntimeError("MAX3421 HCD changed: review startup diagnostic patch")
        patched = patched.replace(before, after)
    output = Path(env.subst("$BUILD_DIR")) / "generated" / "hcd_max3421_bounded.c"
    output.parent.mkdir(parents=True, exist_ok=True)
    if not output.exists() or output.read_text(encoding="utf-8") != patched:
        output.write_text(patched, encoding="utf-8")
    return env.File(str(output))

env.AddBuildMiddleware(bounded_hcd, "*/portable/analog/max3421/hcd_max3421.c")
