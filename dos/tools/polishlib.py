"""Small C lexical helpers for the reconstruction's source audits."""
import re

TOKEN = re.compile(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', re.S)

def masked(source):
    """Hide comments and literals without changing offsets or line numbers."""
    return TOKEN.sub(lambda m: re.sub(r'[^\n]', ' ', m[0]), source)

def functions(source):
    """Enumerate top-level definitions, including Borland's split signatures."""
    code = masked(source)
    depth = 0
    result = []
    for brace in re.finditer(r'[{}]', code):
        pos = brace.start()
        if brace[0] == '{':
            if depth == 0:
                prefix = code[:pos].rstrip()
                if prefix.endswith(')'):
                    end = len(prefix)
                    level, opening = 0, None
                    for i in range(end - 1, -1, -1):
                        if code[i] == ')': level += 1
                        if code[i] == '(':
                            level -= 1
                            if level == 0:
                                opening = i
                                break
                    match = re.search(r'([A-Za-z_]\w*)\s*$', code[:opening])
                    if match:
                        name = match[1]
                        start = source.rfind('\n', 0, match.start()) + 1
                        # Return types are conventionally on their own preceding line.
                        previous = source.rfind('\n', 0, max(0, start - 1)) + 1
                        if re.fullmatch(r'\s*(?:(?:[A-Za-z_]\w*|\*)\s*)+', code[previous:start]):
                            start = previous
                        result.append(dict(name=name, start=start, opening=pos, params=source[opening+1:end-1]))
            depth += 1
        else:
            depth -= 1
            if depth == 0 and result and 'end' not in result[-1]:
                result[-1]['end'] = pos + 1
    return result

C_TOKEN = re.compile(TOKEN.pattern + r'|[A-Za-z_]\w*|(?:0[xX][0-9A-Fa-f]+|\d+)(?:\.\d*)?(?:[Ee][+-]?\d+)?[uUlLfF]*|>>=|<<=|->|\+\+|--|&&|\|\||==|!=|<=|>=|<<|>>|\.\.\.|[^\s]', re.S)
PLACEHOLDER = re.compile(r'\b(?:(?:sub|g|d|loc|lab|unk|pad)_\w*|(?:arg|var|tmp)\d*)\b', re.I)

def c_tokens(source):
    """Return C tokens, preserving literals and ignoring only comments/spacing."""
    return [m[0] for m in C_TOKEN.finditer(source) if not m[0].startswith(('/*', '//'))]

def source_issues(source):
    """Reject reconstruction placeholders, unmarked jumps and embedded code bytes."""
    code = masked(source)
    problems = []
    if PLACEHOLDER.search(code): problems.append('placeholder identifier')
    if re.search(r'\b(?:asm|_asm|__asm|__asm__|__emit__|__emit|_emit)\b', code):
        problems.append('assembler or byte-emission identifier')
    if re.search(r'^\s*#\s*pragma\b', code, re.M): problems.append('unreviewed pragma')
    if re.search(r'\b(?:0x[0-9a-fA-F]+[uUlL]*\s*,\s*){2}0x', code):
        problems.append('raw hex table')
    literals = []
    for token in TOKEN.finditer(source):
        if token[0].startswith('"'): literals.append((token.start(), token.end(), token[0]))
    for i, (start, end, literal) in enumerate(literals):
        combined = literal[1:-1]
        for following in literals[i + 1:]:
            if code[end:following[0]].strip(): break
            combined += following[2][1:-1]
            end = following[1]
        if re.search(r'(?:\\x[0-9a-fA-F]{2}){3}', combined):
            problems.append('raw hex string'); break
    for jump in re.finditer(r'\bgoto\b', code):
        line_start = source.rfind('\n', 0, jump.start()) + 1
        previous = source.rfind('\n', 0, max(0, line_start - 1)) + 1
        line_end = source.find('\n', jump.end())
        context = source[previous:line_end if line_end >= 0 else len(source)]
        if not re.search(r'/\*[^*]*\(sic\).*?\*/', context, re.S):
            problems.append('unannotated goto')
    return problems

def function_comment(source, function):
    """Read the contract immediately before the definition's return type."""
    prefix = source[:function['start']].rstrip()
    match = re.search(r'/\*((?:(?!/\*|\*/).)*)\*/\Z', prefix, re.S)
    return match[1] if match else ''

def documented_address(source, function):
    """Require the original address to end the function contract."""
    block = function_comment(source, function)
    match = re.search(r'Original address: ([0-9A-F]{4}:[0-9A-F]{4}|0x[0-9A-F]{8})\.\s*$', block)
    return match[1] if match else None
