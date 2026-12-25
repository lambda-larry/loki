import gdb
import gdb.printing
import gdb.types

pp = gdb.printing.RegexpCollectionPrettyPrinter('loki')

var_style = gdb.Style('variable').apply

class sv(gdb.ValuePrinter):
    def __init__(self, val):
        self.__val = val

    def display_hint(self):
        return 'string'

    def to_string(self):
        len = int(self.__val['length'])
        return self.__val['s'].string(length=len)


class src_loc(gdb.ValuePrinter):
    def __init__(self, val):
        self.__val = val

    def display_hint(self):
        filename = str(self.__val['filename'])[1:-1]
        if 0 == len(filename):
            return None
        return 'string'

    def to_string(self):
        filename = str(self.__val['filename'])[1:-1]
        if 0 == len(filename):
            return '{}'
        return f'{filename}:{self.__val['line']}:{self.__val['column']}'


class token(gdb.ValuePrinter):
    def __init__(self, val):
        self.__val = val

    def children(self):
        kind = str(self.__val['type'])
        match kind:
            case 'TT_NONE':
                return iter([])
            case _:
                return [(var_style(field.name), self.__val[field.name]) for field in self.__val.type.fields()]


class lexer(gdb.ValuePrinter):
    def __init__(self, val):
        self.__val = val

    def children(self):
        buf = str(self.__val['buf'])
        if buf.endswith('...'):
            buf = buf[:-3]
        buf = eval(buf)
        cur = int(self.__val['cursor']['pos'])
        tok = buf[cur:].split()
        if 0 != len(tok):
            yield (var_style('tok'), f'"{tok[0]}"')
        else:
            yield (var_style('tok'), 'EOF')
        yield (var_style('cursor'), cur)


class ast_node(gdb.ValuePrinter):
    def __init__(self, val):
        self.__val = val

    def children(self):
        if 0 == self.__val['kind']:
            yield 'kind', self.__val['kind']
            return None

        for field in self.__val.type.fields():
            name  = field.name
            value = self.__val[name]

            if value.type.is_scalar and 0 == int(value):
                continue

            if 'token' == value.type.tag and 0 == value['type']:
                continue

            yield var_style(name), value


pp.add_printer('sv',     '^string$', sv)
pp.add_printer('lex_sv', '^lex_sv$', sv)

pp.add_printer('src_loc', '^src_loc$', src_loc)
pp.add_printer('token',   '^token$',   token)
pp.add_printer('lexer',   '^lex$',     lexer)

pp.add_printer('ast_node', '^ast_node$', ast_node)

gdb.printing.register_pretty_printer(gdb.current_objfile(), pp, replace=True)

pp = gdb.printing.RegexpCollectionPrettyPrinter('qbe')

pp.add_printer('qbe_sv', '^qbe_sv$', sv)

gdb.printing.register_pretty_printer(gdb.current_objfile(), pp, replace=True)
