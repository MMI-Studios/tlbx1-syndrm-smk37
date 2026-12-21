#!/usr/bin/env python3
"""Compile SynDRM's native tests, WebAssembly simulator or SMK application. No flashing."""
import argparse, hashlib, importlib.util, json, os, pathlib, re, subprocess, sys
from firmware_version import LABEL, VERSION_FLAG
ROOT = pathlib.Path(__file__).resolve().parents[1]
DONOR = ROOT / 'vendor/melodee'
DUAL_CORE = os.environ.get('AF_DUAL_CORE', '1')
assert DUAL_CORE in ('0', '1'), 'AF_DUAL_CORE must be 0 or 1'
SOURCES = ['engine', 'engine_params', 'effects', 'runtime', 'display', 'presets', 'visual', 'splash', 'patch', 'samples']
EXPORTS = '''af_patch_pending af_patch_request_id af_patch_slot af_patch_bytes af_patch_buffer af_patch_complete af_patch_slots_bank af_patch_slots af_patch_load af_patch_save af_patch_select af_patch_selection af_patch_current af_patch_dirty af_patch_status af_patch_occupied af_patch_reset af_init af_render af_output af_button af_pad af_key af_encoder af_fader
 af_wheel af_midi af_release af_draw af_pad_lights af_button_lights af_control_get
 ac_display_data ac_display_count ac_display_stride ac_display_font
 device_valid vf_get vf_set vf_step vf_set_step vf_lock_count vf_lock vf_set_lock vf_clear_locks vf_kit_load vf_kit vf_setting vf_set_setting vf_fx_get vf_fx_set
 af_visual_data af_visual_bins af_splash_render af_splash_pads vf_preset_count vf_preset_name vf_preset_load vf_preset_loaded vf_meta vf_label vf_knob'''.split()

def run(*cmd):
    subprocess.run([str(x) for x in cmd], check=True, cwd=ROOT)

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('target', choices=['test', 'wasm', 'smk'])
    args = p.parse_args()
    out = ROOT / 'build' / args.target
    out.mkdir(parents=True, exist_ok=True)
    sources = [ROOT / 'src' / (s + '.c') for s in SOURCES]
    if args.target == 'test':
        exe = out / ('syndrm-test.exe' if os.name == 'nt' else 'syndrm-test')
        run(os.environ.get('CC', 'cc'), VERSION_FLAG, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
            '-I'+str(ROOT/'src'), *sources, ROOT/'tests/runtime_test.c', '-lm', '-o', exe)
        run(exe)
        for name, extra in [('smk37_flash_profile', []), ('smk37_update', ['-DTEST_PUBLIC=1'])]:
            target = out / (name + ('-test.exe' if os.name == 'nt' else '-test'))
            run(os.environ.get('CC', 'cc'), '-std=c11', '-O2', *extra,
                '-I'+str(DONOR/'firmware/hal'), '-I'+str(DONOR/'firmware/loader'),
                DONOR/'tests'/(name+'_test.c'), '-o', target)
            run(target)
        storage = out / ('storage-test.exe' if os.name == 'nt' else 'storage-test')
        run(os.environ.get('CC', 'cc'), '-std=c11', '-O2', '-I'+str(ROOT/'src'),
            ROOT/'src/storage.c', ROOT/'tests/storage_banks_test.c', '-o', storage)
        run(storage)
        protocol = out / ('storage-protocol-test.exe' if os.name == 'nt' else 'storage-protocol-test')
        run(os.environ.get('CC', 'cc'), '-std=c11', '-O2', '-I'+str(ROOT/'src'),
            ROOT/'src/storage.c', ROOT/'tests/storage_protocol_test.c', '-o', protocol)
        run(protocol)
        # The storage protocol on simulated flash, driven by tests/saved_data_test.mjs.
        sim = out / ('storage-device-sim.exe' if os.name == 'nt' else 'storage-device-sim')
        run(os.environ.get('CC', 'cc'), '-std=c11', '-O2', '-I'+str(ROOT/'src'),
            ROOT/'src/storage.c', ROOT/'tests/storage_device_sim.c', '-o', sim)
        return
    if args.target == 'wasm':
        env = os.environ.copy()
        env['ZIG_GLOBAL_CACHE_DIR'] = str(out/'zig-cache')
        subprocess.run([str(x) for x in [os.environ.get('ZIG', 'zig'), 'cc', VERSION_FLAG, '-target',
            'wasm32-freestanding', '-O2', '-nostdlib', '-fno-builtin', '-Wl,--no-entry',
            '-Wl,-z,stack-size=0x10000', '-Wl,--initial-memory=0x100000', '-Wl,--max-memory=0x100000',
            '-I'+str(DONOR/'web/audio/include'),
            *['-Wl,--export='+s for s in EXPORTS], *sources, ROOT/'src/wasm_libc.c',
            '-o', ROOT/'web/syndrm.wasm']], check=True, env=env)
        return
    sys.path.insert(0, str(DONOR/'tools'))
    spec = importlib.util.spec_from_file_location('build', DONOR/'tools/build.py')
    b = importlib.util.module_from_spec(spec)
    sys.modules['build'] = b
    spec.loader.exec_module(b)
    from build_smk37_loader import build_loader
    os.environ['JIELI_DOCKER'] = '0'
    b.SRC = ROOT
    b.CFLAGS += ['-I'+str(b.FW/'hal')]
    original = b.tc
    b.tc = lambda tool, *a: original(tool, *[str(x) if isinstance(x, pathlib.Path) else x for x in a])
    gen = out/'gen'
    gen.mkdir(exist_ok=True)
    (gen/'smk37_unit.h').write_text('''#define SMK37_PUBLIC_BUILD 1
#define SMK37_UNIT_TRIM_CRC 0u
#define SMK37_UNIT_HEAD_CRC 0x3a04ad23u
#define SMK37_UNIT_SAMPLE_CRCS {0,0,0}
#define SMK37_UPDATE_PRODUCT "SMK-37_986"
#define SMK37_UPDATE_VERSION "''' + LABEL + '''"
#define SMK37_RELEASE_VERSION "''' + LABEL + '''"
#define USB_STRINGS_OVERRIDE "smk37_usb_strings.h"
''')
    # USB string descriptors (manufacturer / product / audio / updater names), as Animate.
    def usb_string(name, text):
        data = text.encode('utf-16-le')
        return f'static const uint8_t {name}[] = {{{len(data) + 2}, 3, ' + ', '.join(str(b) for b in data) + '};\n'
    usb_product = 'TLBX-1 SynDRM SMK37'
    (gen/'smk37_usb_strings.h').write_text('/* Generated by tools/build.py: USB string descriptors. */\n'
        + usb_string('STR1', 'MMI Studios')
        + '#ifdef MELODEE_LOADER\n' + usb_string('STR2', usb_product + ' Update') + '#else\n' + usb_string('STR2', usb_product) + '#endif\n'
        + '#if MELODEE_USB_AUDIO\n' + usb_string('STR3', usb_product + ' Out') + usb_string('STR4', usb_product + ' In') + '#endif\n')
    build_loader(out, gen, 'SMK-37_986')
    flags = [('-O2' if f == '-Os' else f) for f in b.CFLAGS]
    flags += [VERSION_FLAG, '-DMELODEE_DUAL_CORE='+DUAL_CORE, '-DMELODEE_CACHE_RAM=0', '-DSMK37_ENABLE_USB_AUDIO=1',
              '-DFM1_IRQ_TARGET=1', '-DAF_HARDWARE=1', '-fdata-sections',
              *['-I'+str(x) for x in [ROOT/'src', b.FW/'src', gen, DONOR/'web/audio/include']]]
    objects = []
    for name, source in [('crt0',b.FW/'smk37_crt0.S'),('vec',b.FW/'hal/fm1_vec.S'),
                         ('board',ROOT/'src/hardware_entry.c'),('storage',ROOT/'src/storage.c'),
                         *[(s,ROOT/'src'/(s+'.c')) for s in SOURCES]]:
        obj = out/(name+'.o')
        b.tc('cc', *flags, '-c', source, '-o', obj)
        objects.append(obj)
    elf = out/'syndrm.elf'
    b.tc('pi32v2/bin/ld','--gc-sections','-T',ROOT/'app.ld',*objects,'-o',elf)
    symbols = b.tc('common/bin/objdump','-t',elf)
    (out/'symbols.txt').write_text(symbols)
    def sym(name):
        m = re.search(r'^([0-9a-f]+) .*\s'+re.escape(name)+r'$',symbols,re.M)
        if not m: raise RuntimeError('Missing symbol '+name)
        return int(m[1],16)
    for name in ['fe_render',*(['fm1_core1_main'] if DUAL_CORE == '1' else []),'gr_process','gr_spawn','g8_process','vf_fx_process','af_render_q15','smk37_audio_irq','smk37_scanner_irq','smk37_usb_body']:
        if not sym('_dsp_start') <= sym(name) < sym('_dsp_end'):
            raise RuntimeError('Hot path outside SRAM: '+name)
    from smk_storage_audit import audit_ram
    audit = audit_ram(symbols, b.tc('common/bin/objdump', '-d', '-j', '.ram_text', elf))
    (out/'storage-audit.json').write_text(json.dumps(audit, indent=2)+'\n')
    sections=[('.boot',b.APP_XIP),('.text',sym('_text_load')),('.ram_text',sym('_rt_load')),
              ('.dsp_text',sym('_dsp_load')),('.dsp_tables',sym('_dt_load')),('.data',sym('_data_load'))]
    image=bytearray()
    for section,address in sorted(sections,key=lambda x:x[1]):
        f=out/(section[1:]+'.bin')
        b.tc('common/bin/objcopy','-O','binary','-j',section,elf,f)
        data=f.read_bytes() if f.exists() else b''
        if not data: continue
        offset=address-b.APP_XIP
        if offset<len(image): raise RuntimeError('Overlapping sections')
        image.extend(b'\xff'*(offset-len(image)));image.extend(data)
    image.extend(b'\xff'*(-len(image)%4))
    if len(image)>0x8dfbc or sym('_start')!=b.APP_XIP: raise RuntimeError('Invalid flash bounds')
    (out/'syndrm-candidate.bin').write_bytes(image)
    report=dict(product='SMK-37_986',version=LABEL,bytes=len(image),
        sha256=hashlib.sha256(image).hexdigest(),hardware_tested=False,installable=False,
        device_patch_persistence=True, device_project_persistence=False, user_patch_banks=4, user_patch_slots=64,
        bss_end=hex(sym('_bss_end')),pool_end=hex(sym('_pool_end')),
        resource_bytes=sym('_resource_end')-sym('_resource_start'))
    (out/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__ == '__main__': main()
