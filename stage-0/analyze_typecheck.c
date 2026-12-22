#include "loki.h"
#include "qbe.h"

#define C(x) {.s = x, .length = sizeof (x) - 1, }

static struct type *
ast_typeof(struct ast_node *node)
{
	if (node->symtab)
		return node->symtab->type;


	return &node->type;
}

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
analyze_typecheck(struct ast_node *node, u32 mode, u64 set, void *info, bool *ok)
{
	if (false == *ok)
		goto fail;
	if (nullptr == node)
		goto skip;

	enum
	{
		M_NONE,
		M_TOP_LEVEL,
		M_STMT,
	} m = mode;

	set_recurse(analyze_typecheck);

	switch (node->kind) {
	case AST_NODE_NONE: lk_assert(false, "unreachable code");
	case AST_NODE_MODULE:
		lk_assert(m == M_NONE, "must be zero, anything else is a symptom of error");
		for (struct ast_node *head = node->decl; head; head = head->next) {
			lk_assert(head->identifier.sv.s, "we always have an identifier for declaration");
			recurse(head, M_TOP_LEVEL, set, info, ok);
		}
		for (struct ast_node *head = node->decl; head; head = head->next)
			recurse(head, M_STMT, set, info, ok);
		recurse(node->next, mode, set, info, ok);
		return *ok;
	case AST_NODE_DECL_GVAR:
		switch (m) {
		case M_NONE: lk_assert(false, "cannot happen");
		case M_TOP_LEVEL:
			*ok = type_lookup(node->type_identifier, &node->type);
			break;
		case M_STMT:
			recurse(node->expr, mode, set, info, ok);
			break;
		}
		return *ok;
	case AST_NODE_DECL_FUNC:
		switch (m) {
		case M_NONE: lk_assert(false, "cannot happen");
		case M_TOP_LEVEL:
			node->type.kind = T_FUNC;
			struct type return_type = {};
			if (!(*ok = type_lookup(node->type_identifier, &return_type)))
			     return *ok;
			static size_t g_types_cnt;
			static struct type g_types[1024];
			node->type.return_type  = &g_types[g_types_cnt++];
			*node->type.return_type = return_type;

			for (struct ast_node *hd = node->decl; hd; hd = hd->next) {
				recurse(hd, M_TOP_LEVEL, set, info, ok);
				struct type *type = ast_typeof(node);
				da_append(&type->params, hd->type);
			}
			break;
		case M_STMT:
			recurse(node->stmt, mode, set, info, ok);
			recurse(node->next, mode, set, info, ok);
			break;
		}
		return *ok;
	case AST_NODE_DECL_FUNC_PARAM:
		switch (m) {
		case M_NONE: lk_assert(false, "cannot happen");
		case M_STMT: lk_assert(false, "cannot happen");
		case M_TOP_LEVEL:
			*ok = type_lookup(node->type_identifier, ast_typeof(node));
			break;
		}
		return *ok;
	case AST_NODE_STMT_LIST:
		recurse(node->stmt, mode, set, info, ok);
		recurse(node->next, mode, set, info, ok);
		return *ok;
	case AST_NODE_STMT_RET:
		recurse(node->expr, mode, set, info, ok);
		recurse(node->next, mode, set, info, ok);
		return *ok;
	case AST_NODE_STMT_BREAK:
		recurse(node->next, mode, set, info, ok);
		return *ok;
	case AST_NODE_STMT_CONTINUE:
		recurse(node->next, mode, set, info, ok);
		return *ok;
	case AST_NODE_STMT_DECL_VAR:
		*ok = type_lookup(node->type_identifier, ast_typeof(node));
		recurse(node->next, mode, set, info, ok);
		return *ok;
	case AST_NODE_STMT_EXPR:
		recurse(node->expr, mode, set, info, ok);
		recurse(node->next, mode, set, info, ok);
		return *ok;
	case AST_NODE_STMT_IF:
		recurse(node->expr_cond, mode, set, info, ok);
		recurse(node->t_stmt, mode, set, info, ok);
		recurse(node->f_stmt, mode, set, info, ok);
		recurse(node->next, mode, set, info, ok);
		return *ok;
	case AST_NODE_STMT_LOOP:
		recurse(node->expr_cond, mode, set, info, ok);
		recurse(node->expr_updt, mode, set, info, ok);
		recurse(node->t_stmt, mode, set, info, ok);
		recurse(node->f_stmt, mode, set, info, ok);
		recurse(node->next, mode, set, info, ok);
		return *ok;
	case AST_NODE_EXPR_VAR:
		if (T_FUNC == node->type.kind) {
			diag_error(node->identifier, "function {} used as integer");
			goto fail;
		}
		return *ok;
	case AST_NODE_EXPR_LIT_NUM:
		node->type.kind = T_I32;
		return *ok;
	case AST_NODE_EXPR_CALL:
	{
		if (T_FUNC != ast_typeof(node)->kind) {
			diag_error(node->symtab->token, "identifier {} expected to be a function, got int");
			goto fail;
		}
		u32 param_count = 0;
		for (struct ast_node *head = node->expr; head; head = head->next)
			param_count++;
		if (param_count != ast_typeof(node)->params.count) {
			diag_error(
				node->identifier,
				"mismatch parameter count, expected %u, got %u",
				ast_typeof(node)->params.count,
				param_count
			);
			diag_note(node->symtab->token, "declared here");
			goto fail;
		}
		size_t i = 0;
		for (struct ast_node *head = node->expr; head; head = head->next, i++) {
			recurse(head, mode, set, info, ok);
			if (ast_typeof(head)->kind != ast_typeof(node)->params.data[i].kind) {
				diag_error(
					node->identifier,
					"mismatch parameter type at argument position %zu",
					i + 1
				);
				goto fail;
			}
		}
		return *ok;
	}
	case AST_NODE_EXPR_UN_PRE_NEG:
	case AST_NODE_EXPR_UN_PRE_INC:
	case AST_NODE_EXPR_UN_PRE_DEC:
	case AST_NODE_EXPR_UN_POST_INC:
	case AST_NODE_EXPR_UN_POST_DEC:
		lk_assert(node->expr, "should always have inner expression");
		recurse(node->expr, mode, set, info, ok);
		node->type = node->expr->type;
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
		lk_assert(node->lhs, "should always have lhs expression");
		lk_assert(node->rhs, "should always have rhs expression");
		{
			log_todo_once("correctly typecheck binary expression");
			node->type.kind = T_I32;
		}
		recurse(node->lhs, mode, set, info, ok);
		recurse(node->rhs, mode, set, info, ok);
		return *ok;
	case AST_NODE_LAST: lk_assert(false, "unreachable code");

	}

fail:
	return *ok = false;
skip:
	return *ok;
}
