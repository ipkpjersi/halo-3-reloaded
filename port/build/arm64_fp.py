"""Windows floating-point behaviour for ARM64 game and SDK code on macOS and Android.

Run after the LLVM optimiser. Preserve the target's data layout, calling conventions
and symbol names. Each platform handles its object format separately.
"""
import re

FMF = r'(?:(?:nnan|ninf|nsz|arcp|contract|afn|reassoc|fast) )*'
FUSED_CALL = re.compile(
    rf'^  (%\S+) = (?:tail |notail )?call {FMF}(float|double|<\d+ x (?:float|double)>) '
    r'@llvm\.fmuladd\.[\w.]+\((.*)\)(?: #\d+)?(, !.*)?$'
)
FP_FLAGS = re.compile(r'( = (?:fadd|fsub|fmul|fdiv|frem|fneg) )(' + FMF + r')')
FLOAT_TO_INT = re.compile(
    r'^  (%\S+) = (fptosi|fptoui) (float|double|<\d+ x (?:float|double)>) (.+?) to '
    r'(i(?:8|16|32|64)|<\d+ x i(?:8|16|32|64)>)(, !.*)?$'
)


def split_multiply_add(line, index):
    match = FUSED_CALL.fullmatch(line)
    if not match:
        raise ValueError(f'Unsupported fused multiply-add: {line}')
    result, fp_type, arguments, metadata = match.groups()
    prefix = fp_type + ' '
    first, second, addend = re.split(', (?=' + re.escape(prefix) + ')', arguments)
    product = f'%port.fmul.{index}'
    return [
        f'  {product} = fmul {first}, {second[len(prefix):]}{metadata or ""}',
        f'  {result} = fadd {fp_type} {product}, {addend[len(prefix):]}{metadata or ""}',
    ]


def windows_float_to_int(line, index):
    match = FLOAT_TO_INT.fullmatch(line)
    if not match:
        raise ValueError(f'Unsupported Windows float-to-integer conversion: {line}')
    result, opcode, float_type, value, result_type, metadata = match.groups()
    lanes = float_type.split()[0][1:] if float_type.startswith('<') else None
    fp_type = float_type.split()[-1].rstrip('>')
    int_type = result_type.split()[-1].rstrip('>')
    unsigned = opcode == 'fptoui'
    width = 64 if int_type == 'i64' or (unsigned and int_type == 'i32' and not lanes) else 32

    # LLVM can still combine adjacent casts into vector IR with both vectorizers disabled.
    def shaped_type(element):
        return f'<{lanes} x {element}>' if lanes else element

    def constant(element, value):
        return f'splat ({element} {value})' if lanes else value

    element_int = f'i{width}'
    intermediate = shaped_type(element_int)
    mask_type = shaped_type('i1')
    minimum = constant(element_int, -(1 << (width - 1)))
    upper = constant(fp_type, {32: '0x41E0000000000000', 64: '0x43E0000000000000'}[width])
    lower = constant(fp_type, {32: '0xC1E0000000000000', 64: '0xC3E0000000000000'}[width])
    name = f'%port.cvt.{index}'
    instructions = []

    def signed_conversion(operand, name, output):
        # CVTT returns the signed minimum on overflow and NaN. The select also
        # masks LLVM's poison from fptosi on these inputs.
        instructions.extend([
            f'{name}.lower = fcmp oge {float_type} {operand}, {lower}',
            f'{name}.upper = fcmp olt {float_type} {operand}, {upper}',
            f'{name}.valid = and {mask_type} {name}.lower, {name}.upper',
            f'{name}.raw = fptosi {float_type} {operand} to {intermediate}',
            f'{output} = select {mask_type} {name}.valid, {intermediate} {name}.raw, {intermediate} {minimum}',
        ])

    if unsigned and (int_type == 'i64' or (lanes and int_type == 'i32')):
        # For unsigned i64 and packed unsigned i32, SSE2 masks in a second
        # signed conversion after subtracting 2^(width-1) from the input.
        signed_conversion(value, name, f'{name}.low')
        instructions.append(f'{name}.shifted = fsub {float_type} {value}, {upper}')
        signed_conversion(f'{name}.shifted', f'{name}.high', f'{name}.converted_high')
        instructions.extend([
            f'{name}.mask = ashr {intermediate} {name}.low, {constant(element_int, width - 1)}',
            f'{name}.masked = and {intermediate} {name}.converted_high, {name}.mask',
            f'{result} = or {intermediate} {name}.low, {name}.masked',
        ])
    elif element_int == int_type:
        signed_conversion(value, name, result)
    else:
        narrowed = f'{name}.converted'
        packing_type = intermediate
        signed_conversion(value, name, narrowed)
        if lanes and (int_type == 'i8' or (int_type == 'i16' and not unsigned and int(lanes) > 2)):
            # SSE2 packed stores convert to signed dwords first. Two signed
            # bytes use a word shuffle before PACKSSWB. Unsigned bytes use
            # two PACKUSWB instructions. Wider signed stores use signed packing.
            if int_type == 'i8' and (unsigned or lanes == '2'):
                element_int = 'i16'
                packing_type = shaped_type(element_int)
                instructions.append(f'{name}.words = trunc {intermediate} {narrowed} to {packing_type}')
                narrowed = f'{name}.words'
            magnitude = 1 << (int(int_type[1:]) - (not unsigned))
            lo = constant(element_int, 0 if unsigned else -magnitude)
            hi = constant(element_int, magnitude - 1)
            instructions.extend([
                f'{name}.below = icmp slt {packing_type} {narrowed}, {lo}',
                f'{name}.min = select {mask_type} {name}.below, {packing_type} {lo}, {packing_type} {narrowed}',
                f'{name}.above = icmp sgt {packing_type} {name}.min, {hi}',
                f'{name}.clamped = select {mask_type} {name}.above, {packing_type} {hi}, {packing_type} {name}.min',
            ])
            narrowed = f'{name}.clamped'
            if unsigned:
                # The second PACKUSWB reads the first one's packed bytes as
                # signed words. A positive high byte fills the low byte unless
                # its sign bit is set, in which case the output is zero.
                wide = f'{name}.converted'
                instructions.extend([
                    f'{name}.high_nonzero = icmp sge {intermediate} {wide}, {constant("i32", 1 << 16)}',
                    f'{name}.high_negative = icmp sge {intermediate} {wide}, {constant("i32", 1 << 23)}',
                    f'{name}.from_high = select {mask_type} {name}.high_negative, {packing_type} {lo}, {packing_type} {hi}',
                    f'{name}.packed = select {mask_type} {name}.high_nonzero, {packing_type} {name}.from_high, {packing_type} {narrowed}',
                ])
                narrowed = f'{name}.packed'
        instructions.append(f'{result} = trunc {packing_type} {narrowed} to {result_type}')
    return [f'  {instruction}{metadata or ""}' for instruction in instructions]


def rewrite(line, index):
    """Return the replacement lines for one instruction in Clang's textual IR."""
    # A float-control or optimize pragma can re-enable contraction even with -ffp-contract=off.
    if '@llvm.fmuladd.' in line:
        if line.startswith('declare '):
            return []
        return split_multiply_add(line, index)
    if ' = fptosi ' in line or ' = fptoui ' in line:
        return windows_float_to_int(line, index)
    return [FP_FLAGS.sub(lambda m: m[1] + ''.join(
        flag + ' ' for flag in m[2].split() if flag not in ('contract', 'fast')
    ), line, count=1)]
