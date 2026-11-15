# ZeroTrustUSB: developed with ChatGPT assistance.
"""Trace the pinned TinyUSB enumeration/MSC paths in generated build copies only.

No change to transfer sequencing, class readiness, retries or storage commands.
Match each instrumentation site exactly once; library changes require review.
"""
from pathlib import Path
import re
Import("env")


def replace_once(source, before, after):
    if source.count(before) != 1:
        raise RuntimeError("TinyUSB enumeration trace changed: review " + before[:100])
    return source.replace(before, after)


def trace_source(env, node):
    original = Path(node.srcnode().get_abspath())
    source = original.read_text(encoding="utf-8")
    declaration = '\nextern void ztusb_enum_trace(const char*, uint8_t, uint32_t, uint32_t, uint32_t);\n'
    if original.name == "usbh.c":
        match = re.search(r'enum\s*\{\s*ENUM_IDLE,([\s\S]*?)ENUM_CONFIG_DRIVER\s*\n\};', source)
        if not match:
            raise RuntimeError("TinyUSB enumeration state list changed")
        names = ["ENUM_IDLE"] + re.findall(r'^\s*(ENUM_\w+)', match.group(1), re.M) + ["ENUM_CONFIG_DRIVER"]
        state_names = '\nstatic const char* ztusb_enum_state(uintptr_t state) {\n  switch (state) {\n'
        state_names += ''.join(f'    case {name}: return "{name}";\n' for name in names)
        state_names += '    default: return "ENUM_UNKNOWN";\n  }\n}\n'
        before = "static void process_enumeration(tuh_xfer_t *xfer) {"
        source = replace_once(source, before, declaration + state_names + before + '''
  // The synthetic kickoff transfer initializes only daddr/result/user_data.
  // Its setup pointer and actual_len MUST NOT be inspected.
  bool const synthetic = xfer->user_data == ENUM_ADDR0_DEVICE_DESC;
  ztusb_enum_trace(ztusb_enum_state(xfer->user_data), xfer->daddr,
                   xfer->result, synthetic ? 0 : xfer->actual_len, (uint32_t)xfer->user_data);
  if (!synthetic && xfer->setup) {
    ztusb_enum_trace("CONTROL completed: request/value/index", xfer->daddr,
                     xfer->setup->bRequest, xfer->setup->wValue, xfer->setup->wIndex);
  }''')
        source = replace_once(source, "      dev->configured = 1;", "      dev->configured = 1;\n      ztusb_enum_trace(\"SET_CONFIGURATION completion result\", daddr, xfer->result, 0, 0);")
        before = "      TU_ASSERT(enum_parse_configuration_desc(daddr, (tusb_desc_configuration_t*) _usbh_epbuf.ctrl),);"
        source = replace_once(source, before, '''      bool const parsed = enum_parse_configuration_desc(daddr, (tusb_desc_configuration_t*) _usbh_epbuf.ctrl);
      ztusb_enum_trace("CLASS descriptor parse result", daddr, parsed, 0, 0);
      TU_ASSERT(parsed,);''')
        source = replace_once(source, "      driver->set_config(dev_addr, itf_num);", '''      bool const accepted = driver->set_config(dev_addr, itf_num);
      ztusb_enum_trace("CLASS setup queued: interface/driver/accepted", dev_addr, itf_num, drv_id, accepted);''')
        source = replace_once(source, "static void enum_full_complete(bool success) {", '''static void enum_full_complete(bool success) {
  ztusb_enum_trace("ENUM finished: success", _usbh_data.enumerating_daddr, success, 0, 0);''')
    elif original.name == "msc_host.c":
        source = replace_once(source, '#include "msc_host.h"', '#include "msc_host.h"\n' + declaration)
        source = replace_once(source, "  p_msc->stage = MSC_STAGE_CMD;", '''  p_msc->stage = MSC_STAGE_CMD;
  ztusb_enum_trace("MSC command queued: opcode/bytes/LUN", daddr, cbw->command[0], cbw->total_bytes, cbw->lun);''')
        source = replace_once(source, "    (void) usbh_edpt_release(daddr, p_msc->ep_out);", '''    ztusb_enum_trace("MSC ERROR: command transfer not queued", daddr, cbw->command[0], p_msc->ep_out, 0);
    (void) usbh_edpt_release(daddr, p_msc->ep_out);''')
        source = replace_once(source, "  switch (p_msc->stage) {", '''  ztusb_enum_trace("MSC bulk completed: stage/endpoint/result", dev_addr, p_msc->stage, ep_addr, event);
  ztusb_enum_trace("MSC bulk details: opcode/bytes/expected-CBW", dev_addr, cbw->command[0], xferred_bytes, sizeof(msc_cbw_t));
  switch (p_msc->stage) {''')
        source = replace_once(source, "    case MSC_STAGE_STATUS:\n      // SCSI op is complete", '''    case MSC_STAGE_STATUS:
      ztusb_enum_trace("MSC CSW: opcode/status/residue", dev_addr, cbw->command[0], csw->status, csw->data_residue);
      // SCSI op is complete''')
        source = replace_once(source, "  //------------- Get Max Lun -------------//", '''  ztusb_enum_trace("MSC GET_MAX_LUN queued", daddr, itf_num, 0, 0);
  //------------- Get Max Lun -------------//''')
        source = replace_once(source, "  // MAXLUN's response is minus 1 by specs, STALL means 1", '''  ztusb_enum_trace("MSC GET_MAX_LUN completed: result/bytes", daddr, xfer->result, xfer->actual_len, 0);
  // MAXLUN's response is minus 1 by specs, STALL means 1''')
        source = replace_once(source, "  // Mark enumeration is complete", '''  ztusb_enum_trace("MSC capacity discovery complete", dev_addr, p_msc->capacity[cbw->lun].block_count, p_msc->capacity[cbw->lun].block_size, cbw->lun);
  // Mark enumeration is complete''')
        before = "static bool config_request_sense_complete(uint8_t dev_addr, tuh_msc_complete_data_t const* cb_data) {"
        source = replace_once(source, before, before + '''
  if (cb_data->csw->status == 0 && cb_data->scsi_data) {
    uint8_t const *sense = (uint8_t const*)cb_data->scsi_data;
    ztusb_enum_trace("MSC sense: key/ASC/ASCQ", dev_addr, sense[2] & 0x0f, sense[12], sense[13]);
  }''')
    else:
        raise RuntimeError("Unexpected enumeration trace source")
    # Generated copies no longer sit beside the original private headers.
    # Resolve quoted sibling includes against the library's existing src root.
    siblings = ("hcd.h", "usbh_pvt.h", "hub.h") if original.name == "usbh.c" else ("msc_host.h",)
    prefix = "host/" if original.name == "usbh.c" else "class/msc/"
    for header in siblings:
        source = replace_once(source, f'#include "{header}"', f'#include "{prefix}{header}"')
    output = Path(env.subst("$BUILD_DIR")) / "generated" / ("traced_" + original.name)
    output.parent.mkdir(parents=True, exist_ok=True)
    if not output.exists() or output.read_text(encoding="utf-8") != source:
        output.write_text(source, encoding="utf-8")
    return env.File(str(output))


env.AddBuildMiddleware(trace_source, "*/host/usbh.c")
env.AddBuildMiddleware(trace_source, "*/class/msc/msc_host.c")
