#include "loki.h"
#include "lex.h"


//
// [ ]: node
//  x : null
//
// [ ] <-+
//       |
// x <- [ ] <- [ ] <- [ ] <- [ ] <-+
//                                 |
//                           x <- [ ] <- [ ] <- [ ] <- [ ]
//
//

//
//
// [ ] <-+
//       |
//      [ ] <-+
//            |                    |
//           [ ] <- [ ] <- [ ] <- [ ]
//

struct symtab *g_symtab_current      = &(struct symtab){};

extern struct symtab *
symtab_alloc(void)
{
	static size_t g_symtab_entries_cnt = 0;
	static struct symtab g_symtab_entries[1024];
	return &g_symtab_entries[g_symtab_entries_cnt++];
}

extern void
symtab_enter(void)
{
	struct symtab *current = symtab_alloc();
	current->parent = g_symtab_current;
	g_symtab_current = current;
}

extern void
symtab_close(void)
{
	g_symtab_current = g_symtab_current->parent;
}

static size_t g_id;

extern void
symtab_reset(void)
{
	g_id = 0;
}

extern struct symtab *
symtab_insert(struct token token, bool global, bool external, struct type *type)
{
	struct symtab *symtab = symtab_alloc();
	symtab->parent   = g_symtab_current->parent;
	symtab->symbol   = token.sv;
	symtab->token    = token;
	symtab->prev     = g_symtab_current;
	symtab->id       = global ? 0 : ++g_id;
	symtab->global   = global;
	symtab->external = external;
	symtab->type     = type;
	return g_symtab_current = symtab;
}

extern bool
symtab_find_scope_local(struct string symbol, struct symtab **ret)
{
	for (struct symtab *symtab = g_symtab_current; symtab; symtab = symtab->prev)
		if (sv_eq(symtab->symbol, symbol))
			return (*ret = symtab);

	return false;
}

extern bool
symtab_find_scope_full(struct string symbol, struct symtab **ret)
{
	for (struct symtab *symtab = g_symtab_current; symtab; symtab = symtab->prev ?: symtab->parent)
		if (sv_eq(symtab->symbol, symbol))
			return (*ret = symtab);

	return false;
}
