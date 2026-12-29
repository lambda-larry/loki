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
		{ .name = C("i64"),  .type = { .kind = T_I64 }, },
#if 0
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

	diag_token_error(type, "type {} not valid");

	return false;
}


extern bool
analyze_typecheck(struct ast_node *node, u32 mode, enum type_mask expected_typeset, void *info, bool *ok)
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
			recurse(head, M_TOP_LEVEL, expected_typeset, info, ok);
		}
		for (struct ast_node *head = node->decl; head; head = head->next)
			recurse(head, M_STMT, expected_typeset, info, ok);
		recurse(node->next, mode, expected_typeset, info, ok);
		return *ok;
	case AST_NODE_DECL_GVAR:
	{
		struct type *type = ast_typeof(node);
		switch (m) {
		case M_NONE: lk_assert(false, "cannot happen");
		case M_TOP_LEVEL:
			*ok = type_lookup(node->type_identifier, type);
			node->type = *type;
			break;
		case M_STMT:
			recurse(node->expr, mode, 1u << type->kind, info, ok);
			break;
		}
		return *ok;
	}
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

			struct type *type = ast_typeof(node);
			type->return_type  = &g_types[g_types_cnt++];
			*type->return_type = return_type;

			for (struct ast_node *hd = node->decl; hd; hd = hd->next) {
				recurse(hd, M_TOP_LEVEL, expected_typeset, info, ok);
				da_append(&type->params, hd->type);
			}
			break;
		case M_STMT:
			recurse(node->stmt, mode, 1u << ast_typeof(node)->return_type->kind, info, ok);
			recurse(node->next, mode, expected_typeset, info, ok);
			break;
		}
		return *ok;
	case AST_NODE_DECL_FUNC_PARAM:
		switch (m) {
		case M_NONE: lk_assert(false, "cannot happen");
		case M_STMT: lk_assert(false, "cannot happen");
		case M_TOP_LEVEL:
			struct type *type = ast_typeof(node);
			*ok = type_lookup(node->type_identifier, type);
			node->type = *type;
			break;
		}
		return *ok;
	case AST_NODE_STMT_LIST:
		recurse(node->stmt, mode, expected_typeset, info, ok);
		recurse(node->next, mode, expected_typeset, info, ok);
		return *ok;
	case AST_NODE_STMT_RET:
		recurse(node->expr, mode, expected_typeset, info, ok);
		recurse(node->next, mode, expected_typeset, info, ok);
		return *ok;
	case AST_NODE_STMT_BREAK:
		recurse(node->next, mode, expected_typeset, info, ok);
		return *ok;
	case AST_NODE_STMT_CONTINUE:
		recurse(node->next, mode, expected_typeset, info, ok);
		return *ok;
	case AST_NODE_STMT_DECL_VAR:
		*ok = type_lookup(node->type_identifier, ast_typeof(node));
		recurse(node->expr, mode, 1u << ast_typeof(node)->kind, info, ok);
		recurse(node->next, mode, expected_typeset, info, ok);
		return *ok;
	case AST_NODE_STMT_EXPR:
		recurse(node->expr, mode, 0xFFFFFFFFu, info, ok);
		recurse(node->next, mode, expected_typeset, info, ok);
		return *ok;
	case AST_NODE_STMT_IF:
		recurse(node->expr_cond, mode, TM_BOOL|TM_INTEGER, info, ok);
		recurse(node->t_stmt, mode, expected_typeset, info, ok);
		recurse(node->f_stmt, mode, expected_typeset, info, ok);
		recurse(node->next, mode, expected_typeset, info, ok);
		return *ok;
	case AST_NODE_STMT_LOOP:
		recurse(node->expr_cond, mode, TM_BOOL|TM_INTEGER, info, ok);
		recurse(node->expr_updt, mode, 0xFFFFFFFFu, info, ok);
		recurse(node->t_stmt, mode, expected_typeset, info, ok);
		recurse(node->f_stmt, mode, expected_typeset, info, ok);
		recurse(node->next, mode, expected_typeset, info, ok);
		return *ok;
	case AST_NODE_EXPR_VAR:
	{
		const struct type *type = ast_typeof(node);
		if (0 == ((1u << type->kind) & expected_typeset)) {
			log_todo_once("refactor this switch to a function");
			const char *expected = nullptr;
			const char *actually = nullptr;
			switch (expected_typeset) {
			case TM_NONE:    lk_assert(false, "imposible code");
			case TM_VOID:    expected = "void";     break;
			case TM_I08:     expected = "i08";      break;
			case TM_I16:     expected = "i16";      break;
			case TM_I32:     expected = "i32";      break;
			case TM_I64:     expected = "i64";      break;
			case TM_U08:     expected = "u08";      break;
			case TM_U16:     expected = "u16";      break;
			case TM_U32:     expected = "u32";      break;
			case TM_U64:     expected = "u64";      break;
			case TM_B08:     expected = "b08";      break;
			case TM_B16:     expected = "b16";      break;
			case TM_B32:     expected = "b32";      break;
			case TM_B64:     expected = "b64";      break;
			case TM_F16:     expected = "f16";      break;
			case TM_F32:     expected = "f32";      break;
			case TM_F64:     expected = "f64";      break;
			case TM_FUNC:    expected = "function"; break;
			case TM_BOOL:    expected = "Boolean";  break;
			case TM_INTEGER: expected = "Integer";  break;
			case TM_BOOL|TM_INTEGER:
				expected = "Boolean or Integer";
				break;
			}
			switch (type->kind) {
			case T_NONE:    lk_assert(false, "imposible code");
			case T_VOID:    actually = "void";     break;
			case T_I08:     actually = "i08";      break;
			case T_I16:     actually = "i16";      break;
			case T_I32:     actually = "i32";      break;
			case T_I64:     actually = "i64";      break;
			case T_U08:     actually = "u08";      break;
			case T_U16:     actually = "u16";      break;
			case T_U32:     actually = "u32";      break;
			case T_U64:     actually = "u64";      break;
			case T_B08:     actually = "b08";      break;
			case T_B16:     actually = "b16";      break;
			case T_B32:     actually = "b32";      break;
			case T_B64:     actually = "b64";      break;
			case T_F16:     actually = "f16";      break;
			case T_F32:     actually = "f32";      break;
			case T_F64:     actually = "f64";      break;
			case T_FUNC:    actually = "function"; break;
			}
			diag_token_error(node->identifier, "variable {} has mismatched type, expected %s, got %s", expected, actually);
			goto fail;
		}
		node->type = *type;
		return *ok;
	}
	case AST_NODE_EXPR_LIT_NUM:
	{
		struct type *type = ast_typeof(node);
		switch (expected_typeset) {
		case TM_NONE:    lk_assert(false, "imposible code");
		case TM_FUNC:
		case TM_VOID:
			lk_assert(false, "todo typemismatch error msg");
		case TM_I08:     type->kind = T_I08; break;
		case TM_I16:     type->kind = T_I16; break;
		case TM_I32:     type->kind = T_I32; break;
		case TM_I64:     type->kind = T_I64; break;
		case TM_U08:     type->kind = T_U08; break;
		case TM_U16:     type->kind = T_U16; break;
		case TM_U32:     type->kind = T_U32; break;
		case TM_U64:     type->kind = T_U64; break;
		case TM_B08:     type->kind = T_B08; break;
		case TM_B16:     type->kind = T_B16; break;
		case TM_B32:     type->kind = T_B32; break;
		case TM_B64:     type->kind = T_B64; break;
		case TM_F16:     type->kind = T_F16; break;
		case TM_F32:     type->kind = T_F32; break;
		case TM_F64:     type->kind = T_F64; break;
		case TM_BOOL:    type->kind = T_B32; break;
		case TM_INTEGER: type->kind = T_I32; break;
		case TM_BOOL|TM_INTEGER:
			type->kind = T_I32;
			break;
		}
		return *ok;
	}
	case AST_NODE_EXPR_CALL:
	{
		const struct type *type = ast_typeof(node);
		if (T_FUNC != type->kind) {
			log_todo_once("update type error message");
			diag_token_error(node->symtab->token, "identifier {} expected to be a function, got int");
			goto fail;
		}
		size_t i = 0;
		for (struct ast_node *head = node->expr; head; head = head->next)
			i++;
		if (i != type->params.count) {
			diag_token_error(
				node->identifier,
				"mismatch parameter count, expected %u, got %u",
				type->params.count,
				i
			);
			diag_token_note(node->symtab->token, "declared here");
			goto fail;
		}
		i = 0;
		for (struct ast_node *head = node->expr; head; head = head->next, i++) {
			if (!recurse(head, mode, 1u << type->params.data[i].kind, info, ok))
				goto fail;
			if (ast_typeof(head)->kind != ast_typeof(node)->params.data[i].kind) {
				diag_token_error(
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
		log_todo_once("handle mismatched types/implicit type conversion");
		lk_assert(node->expr, "should always have inner expression");
		recurse(node->expr, mode, expected_typeset, info, ok);
		node->type = *ast_typeof(node->expr);
		return *ok;
	case AST_NODE_EXPR_BIN_ASS:
		log_todo_once("handle mismatched types/implicit type conversion");
		lk_assert(node->lhs, "should always have lhs expression");
		lk_assert(node->rhs, "should always have rhs expression");
		recurse(node->lhs, mode, expected_typeset, info, ok);
		recurse(node->rhs, mode, 1u << ast_typeof(node->lhs)->kind, info, ok);
		node->type = *ast_typeof(node->rhs);
		return *ok;
	case AST_NODE_EXPR_BIN_COMP_ADD:     [[fallthrough]];
	case AST_NODE_EXPR_BIN_COMP_SUB:     [[fallthrough]];
	case AST_NODE_EXPR_BIN_COMP_MUL:     [[fallthrough]];
	case AST_NODE_EXPR_BIN_COMP_SDIV:    [[fallthrough]];
	case AST_NODE_EXPR_BIN_COMP_UDIV:    [[fallthrough]];
	case AST_NODE_EXPR_BIN_COMP_SMOD:    [[fallthrough]];
	case AST_NODE_EXPR_BIN_COMP_UMOD:    [[fallthrough]];
	case AST_NODE_EXPR_BIN_COMP_BAND:    [[fallthrough]];
	case AST_NODE_EXPR_BIN_COMP_BOR:     [[fallthrough]];
	case AST_NODE_EXPR_BIN_COMP_BXOR:    [[fallthrough]];
	case AST_NODE_EXPR_BIN_COMP_XLSHIFT: [[fallthrough]];
	case AST_NODE_EXPR_BIN_COMP_SRSHIFT: [[fallthrough]];
	case AST_NODE_EXPR_BIN_COMP_URSHIFT: [[fallthrough]];
	case AST_NODE_EXPR_BIN_ADD:          [[fallthrough]];
	case AST_NODE_EXPR_BIN_SUB:          [[fallthrough]];
	case AST_NODE_EXPR_BIN_MUL:          [[fallthrough]];
	case AST_NODE_EXPR_BIN_SDIV:         [[fallthrough]];
	case AST_NODE_EXPR_BIN_UDIV:         [[fallthrough]];
	case AST_NODE_EXPR_BIN_SMOD:         [[fallthrough]];
	case AST_NODE_EXPR_BIN_UMOD:
		log_todo_once("handle mismatched types/implicit type conversion");
		lk_assert(node->lhs, "should always have lhs expression");
		lk_assert(node->rhs, "should always have rhs expression");
		recurse(node->lhs, mode, TM_INTEGER, info, ok);
		recurse(node->rhs, mode, TM_INTEGER, info, ok);
		node->type = *ast_typeof(node->rhs);
		return *ok;
	case AST_NODE_EXPR_BIN_BAND: [[fallthrough]];
	case AST_NODE_EXPR_BIN_BOR:  [[fallthrough]];
	case AST_NODE_EXPR_BIN_BXOR:
		log_todo_once("handle mismatched types/implicit type conversion");
		lk_assert(node->lhs, "should always have lhs expression");
		lk_assert(node->rhs, "should always have rhs expression");
		recurse(node->lhs, mode, TM_BOOL, info, ok);
		recurse(node->rhs, mode, TM_BOOL, info, ok);
		node->type = *ast_typeof(node->rhs);
		return *ok;
	case AST_NODE_EXPR_BIN_LAND: [[fallthrough]];
	case AST_NODE_EXPR_BIN_LOR:
		log_todo_once("handle mismatched types/implicit type conversion");
		lk_assert(node->lhs, "should always have lhs expression");
		lk_assert(node->rhs, "should always have rhs expression");
		recurse(node->lhs, mode, TM_BOOL, info, ok);
		recurse(node->rhs, mode, TM_BOOL, info, ok);
		node->type = *ast_typeof(node->rhs);
		return *ok;
	case AST_NODE_EXPR_BIN_EQ:  [[fallthrough]];
	case AST_NODE_EXPR_BIN_NE:  [[fallthrough]];
	case AST_NODE_EXPR_BIN_SLE: [[fallthrough]];
	case AST_NODE_EXPR_BIN_SLT: [[fallthrough]];
	case AST_NODE_EXPR_BIN_SGE: [[fallthrough]];
	case AST_NODE_EXPR_BIN_SGT: [[fallthrough]];
	case AST_NODE_EXPR_BIN_ULE: [[fallthrough]];
	case AST_NODE_EXPR_BIN_ULT: [[fallthrough]];
	case AST_NODE_EXPR_BIN_UGE: [[fallthrough]];
	case AST_NODE_EXPR_BIN_UGT:
		log_todo_once("handle mismatched types/implicit type conversion");
		lk_assert(node->lhs, "should always have lhs expression");
		lk_assert(node->rhs, "should always have rhs expression");
		recurse(node->lhs, mode, TM_INTEGER, info, ok);
		recurse(node->rhs, mode, TM_INTEGER, info, ok);
		node->type.kind = T_B08;
		return *ok;
	case AST_NODE_EXPR_BIN_XLSHIFT: [[fallthrough]];
	case AST_NODE_EXPR_BIN_SRSHIFT: [[fallthrough]];
	case AST_NODE_EXPR_BIN_URSHIFT:
		log_todo_once("handle mismatched types/implicit type conversion");
		lk_assert(node->lhs, "should always have lhs expression");
		lk_assert(node->rhs, "should always have rhs expression");
		recurse(node->lhs, mode, TM_INTEGER, info, ok);
		recurse(node->rhs, mode, TM_INTEGER, info, ok);
		node->type = *ast_typeof(node->lhs);
		return *ok;
	case AST_NODE_EXPR_BIN_SEQ:
		log_todo_once("handle mismatched types/implicit type conversion");
		lk_assert(node->lhs, "should always have lhs expression");
		lk_assert(node->rhs, "should always have rhs expression");
		recurse(node->lhs, mode, 0xFFFFFFFFu, info, ok);
		recurse(node->rhs, mode, expected_typeset, info, ok);
		node->type = *ast_typeof(node->rhs);
		return *ok;
	case AST_NODE_LAST: lk_assert(false, "unreachable code");

	}

fail:
	return *ok = false;
skip:
	return *ok;
}
