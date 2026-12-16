#include "loki.h"
#include "qbe.h"

extern bool
analyze_typecheck(struct ast_node *node, bool *ok)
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
				head->symtab->type.kind = T_I32;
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
			recurse(head, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_DECL_GVAR:
		recurse(node->expr, ok);
		return *ok;
	case AST_NODE_DECL_FUNC:
		recurse(node->decl, ok);
		recurse(node->stmt, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_DECL_FUNC_PARAM:
		node->symtab->type.kind = T_I32;
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_LIST:
		recurse(node->stmt, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_RET:
		recurse(node->expr, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_BREAK:
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_CONTINUE:
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_DECL_VAR:
		node->symtab->type.kind = T_I32;
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_EXPR:
		recurse(node->expr, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_IF:
		recurse(node->expr_cond, ok);
		recurse(node->t_stmt, ok);
		recurse(node->f_stmt, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_LOOP:
		recurse(node->expr_cond, ok);
		recurse(node->expr_updt, ok);
		recurse(node->t_stmt, ok);
		recurse(node->f_stmt, ok);
		recurse(node->next, ok);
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
			recurse(head, ok);
		return *ok;
	}
	case AST_NODE_EXPR_UN_PRE_NEG:
	case AST_NODE_EXPR_UN_PRE_INC:
	case AST_NODE_EXPR_UN_PRE_DEC:
	case AST_NODE_EXPR_UN_POST_INC:
	case AST_NODE_EXPR_UN_POST_DEC:
		recurse(node->expr, ok);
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
		recurse(node->lhs, ok);
		recurse(node->rhs, ok);
		return *ok;
	case AST_NODE_LAST: lk_assert(false, "unreachable code");

	}

fail:
	return *ok = false;
skip:
	return *ok;
}
