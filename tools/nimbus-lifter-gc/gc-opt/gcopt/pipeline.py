# Copyright (c) 2026 The Nimbus Project. All rights reserved.
def add_header(text, sha):
    line = '#include "gcopt_rt.h"  /* gc-opt runtime %s */' % sha
    if '#include "gcopt_rt.h"' in text:
        return text
    import re
    m = re.search(r'^#include "sagas_dc\.h"$', text, re.M) or re.search(r'^#include .*generated\.h"$', text, re.M)
    return text[:m.end()] + '\n' + line + text[m.end():]
