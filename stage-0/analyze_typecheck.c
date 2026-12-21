#include "loki.h"
#include "qbe.h"

#define C(x) {.s = x, .length = sizeof (x) - 1, }

static bool
type_lookup(struct token type, struct type *out)
{

	struct typeinfo {
		struct string name;
		struct type   type;
	};


	static struct typeinfo g_typeinfo_tbl[] = {
		{ .name = C("i32"),  .type = { .kind = T_I32 }, },
#if 0
		{ .name = C("i08"),  .type = { .kind = T_I08 }, },
		{ .name = C("i8"),   .type = { .kind = T_I08 }, },
		{ .name = C("i16"),  .type = { .kind = T_I16 }, },
#endif
#if 0
		{ .name = C("i64"),  .type = { .kind = T_I64 }, },
		{ .name = C("u08"),  .type = { .kind = T_I08 }, },
		{ .name = C("u8"),   .type = { .kind = T_I08 }, },
		{ .name = C("u16"),  .type = { .kind = T_I16 }, },
		{ .name = C("u32"),  .type = { .kind = T_I32 }, },
		{ .name = C("u64"),  .type = { .kind = T_I64 }, },
		{ .name = C("bool"), .type = { .kind = T_I08 }, },
		{ .name = C("b08"),  .type = { .kind = T_I08 }, },
		{ .name = C("b8"),   .type = { .kind = T_I08 }, },
		{ .name = C("b16"),  .type = { .kind = T_I16 }, },
		{ .name = C("b32"),  .type = { .kind = T_I32 }, },
		{ .name = C("b64"),  .type = { .kind = T_I64 }, },
#endif
	};

	for (size_t i = 0; i < LEN(g_typeinfo_tbl); i++) {
		if (sv_eq(g_typeinfo_tbl[i].name, type.sv)) {
			*out = g_typeinfo_tbl[i].type;
			return true;
		}
	}

	diag_error(type, "type {} not valid");

	return false;
}

extern bool
analyze_typecheck(struct ast_node *node, u64 set, void *info, bool *ok)
{
	if (false == *ok)
		goto fail;
	if (nullptr == node)
		goto skip;

	set_recurse(analyze_typecheck);

	switch (node->kind) {
	case AST_NODE_NONE: lk_assert(false, "unreachable code");
	case AST_NODE_MODULE:
		for (struct ast_node *head = node->decl; head; head = head->next) {
			lk_assert(head->identifier.sv.s, "we always have an identifier for declaration");

			switch (head->kind) {
			default: lk_assert(false, "unreachable code");
			case AST_NODE_DECL_GVAR:
				if (!(*ok = type_lookup(head->type_identifier, &head->symtab->type)))
					return *ok;
				break;
			case AST_NODE_DECL_FUNC:
				head->symtab->type.kind        = T_FUNC;
				head->symtab->type.param_count = 0;
				for (struct ast_node *hd = head->decl; hd; hd = hd->next)
					head->symtab->type.param_count++;
				break;
			}
		}
		for (struct ast_node *head = node->decl; head; head = head->next)
			recurse(head, set, info, ok);
		recurse(node->next, set, info, ok);
		return *ok;
	case AST_NODE_DECL_GVAR:
		recurse(node->expr, set, info, ok);
		return *ok;
	case AST_NODE_DECL_FUNC:
		recurse(node->decl, set, info, ok);
		recurse(node->stmt, set, info, ok);
		recurse(node->next, set, info, ok);
		return *ok;
	case AST_NODE_DECL_FUNC_PARAM:
		*ok = type_lookup(node->type_identifier, &node->symtab->type);
		recurse(node->next, set, info, ok);
		return *ok;
	case AST_NODE_STMT_LIST:
		recurse(node->stmt, set, info, ok);
		recurse(node->next, set, info, ok);
		return *ok;
	case AST_NODE_STMT_RET:
		recurse(node->expr, set, info, ok);
		recurse(node->next, set, info, ok);
		return *ok;
	case AST_NODE_STMT_BREAK:
		recurse(node->next, set, info, ok);
		return *ok;
	case AST_NODE_STMT_CONTINUE:
		recurse(node->next, set, info, ok);
		return *ok;
	case AST_NODE_STMT_DECL_VAR:
		*ok = type_lookup(node->type_identifier, &node->symtab->type);
		recurse(node->next, set, info, ok);
		return *ok;
	case AST_NODE_STMT_EXPR:
		recurse(node->expr, set, info, ok);
		recurse(node->next, set, info, ok);
		return *ok;
	case AST_NODE_STMT_IF:
		recurse(node->expr_cond, set, info, ok);
		recurse(node->t_stmt, set, info, ok);
		recurse(node->f_stmt, set, info, ok);
		recurse(node->next, set, info, ok);
		return *ok;
	case AST_NODE_STMT_LOOP:
		recurse(node->expr_cond, set, info, ok);
		recurse(node->expr_updt, set, info, ok);
		recurse(node->t_stmt, set, info, ok);
		recurse(node->f_stmt, set, info, ok);
		recurse(node->next, set, info, ok);
		return *ok;
	case AST_NODE_EXPR_VAR:
		if (T_FUNC == node->symtab->type.kind) {
			diag_error(node->identifier, "function {} used as integer");
			goto fail;
		}
		return *ok;
	case AST_NODE_EXPR_LIT_NUM:
		return *ok;
	case AST_NODE_EXPR_CALL:
	{
		if (T_FUNC != node->symtab->type.kind) {
			diag_error(node->symtab->token, "identifier {} expected to be a function, got int");
			goto fail;
		}
		u32 param_count = 0;
		for (struct ast_node *head = node->expr; head; head = head->next)
			param_count++;
		if (param_count != node->symtab->type.param_count) {
			diag_error(
				node->identifier,
				"mismatch parameter count, expected %u, got %u",
				node->symtab->type.param_count,
				param_count
			);
			diag_note(node->symtab->token, "declared here");
			goto fail;
		}
		for (struct ast_node *head = node->expr; head; head = head->next)
			recurse(head, set, info, ok);
		return *ok;
	}
	case AST_NODE_EXPR_UN_PRE_NEG:
	case AST_NODE_EXPR_UN_PRE_INC:
	case AST_NODE_EXPR_UN_PRE_DEC:
	case AST_NODE_EXPR_UN_POST_INC:
	case AST_NODE_EXPR_UN_POST_DEC:
		recurse(node->expr, set, info, ok);
		return *ok;
	case AST_NODE_EXPR_BIN_ASS:
	case AST_NODE_EXPR_BIN_COMP_ADD:
	case AST_NODE_EXPR_BIN_COMP_SUB:
	case AST_NODE_EXPR_BIN_COMP_MUL:
	case AST_NODE_EXPR_BIN_COMP_SDIV:
	case AST_NODE_EXPR_BIN_COMP_UDIV:
	case AST_NODE_EXPR_BIN_COMP_SMOD:
	case AST_NODE_EXPR_BIN_COMP_UMOD:
	case AST_NODE_EXPR_BIN_COMP_BAND:
	case AST_NODE_EXPR_BIN_COMP_BOR:
	case AST_NODE_EXPR_BIN_COMP_BXOR:
	case AST_NODE_EXPR_BIN_COMP_XLSHIFT:
	case AST_NODE_EXPR_BIN_COMP_SRSHIFT:
	case AST_NODE_EXPR_BIN_COMP_URSHIFT:
	case AST_NODE_EXPR_BIN_ADD:
	case AST_NODE_EXPR_BIN_SUB:
	case AST_NODE_EXPR_BIN_MUL:
	case AST_NODE_EXPR_BIN_SDIV:
	case AST_NODE_EXPR_BIN_UDIV:
	case AST_NODE_EXPR_BIN_SMOD:
	case AST_NODE_EXPR_BIN_UMOD:
	case AST_NODE_EXPR_BIN_BAND:
	case AST_NODE_EXPR_BIN_BOR:
	case AST_NODE_EXPR_BIN_BXOR:
	case AST_NODE_EXPR_BIN_LAND:
	case AST_NODE_EXPR_BIN_LOR:
	case AST_NODE_EXPR_BIN_EQ:
	case AST_NODE_EXPR_BIN_NE:
	case AST_NODE_EXPR_BIN_SLE:
	case AST_NODE_EXPR_BIN_SLT:
	case AST_NODE_EXPR_BIN_SGE:
	case AST_NODE_EXPR_BIN_SGT:
	case AST_NODE_EXPR_BIN_ULE:
	case AST_NODE_EXPR_BIN_ULT:
	case AST_NODE_EXPR_BIN_UGE:
	case AST_NODE_EXPR_BIN_UGT:
	case AST_NODE_EXPR_BIN_XLSHIFT:
	case AST_NODE_EXPR_BIN_SRSHIFT:
	case AST_NODE_EXPR_BIN_URSHIFT:
	case AST_NODE_EXPR_BIN_SEQ:
		recurse(node->lhs, set, info, ok);
		recurse(node->rhs, set, info, ok);
		return *ok;
	case AST_NODE_LAST: lk_assert(false, "unreachable code");

	}

fail:
	return *ok = false;
skip:
	return *ok;
}
