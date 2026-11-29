#include "loki.h"
#include "lex.h"

struct symtab *g_symtab_parent;
struct symtab *g_symtab_current;
struct symtab g_symtab_entries[1024];
size_t g_symtab_entries_cnt;

extern struct symtab *
symtab_alloc(void)
{
	return &g_symtab_entries[g_symtab_entries_cnt++];
}

extern void
symtab_enter(void)
{
	g_symtab_parent  = g_symtab_current;
	g_symtab_current = nullptr;
}

extern void
symtab_close(void)
{
	g_symtab_current = g_symtab_parent;
	g_symtab_parent  = g_symtab_current ? g_symtab_current->parent : nullptr;
}

extern struct symtab *
symtab_insert(struct token token)
{
	struct symtab *symtab = symtab_alloc();
	symtab->parent   = g_symtab_parent;
	symtab->symbol   = token.sv;
	symtab->token    = token;
	symtab->prev     = g_symtab_current;
	symtab->id       = g_symtab_entries_cnt;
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
