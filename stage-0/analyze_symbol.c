#include "loki.h"
#include "qbe.h"

extern bool
analyze_symbol(struct ast_node *node, bool *ok)
{
	if (false == *ok)
		goto fail;
	if (nullptr == node)
		goto skip;

	set_recurse(analyze_symbol);

	switch (node->kind) {
	case AST_NODE_NONE: lk_assert(false, "unreachable code");
	case AST_NODE_MODULE:
		for (struct ast_node *head = node->decl; head; head = head->next) {
			lk_assert(head->identifier.sv.s, "we always have an identifier for declaration");

			struct symtab *symtab = {};
			if (symtab_find_scope_local(head->identifier.sv, &symtab)) {
				diag_token_error(head->identifier, "global symbol {} already declared");
				diag_token_note(symtab->token, "declared here");
				return *ok = false;
			}
			head->symtab = symtab_insert(
				head->identifier,
				true,
				head->external,
				&head->type
			);
		}
		for (struct ast_node *head = node->decl; head; head = head->next)
			recurse(head, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_DECL_GVAR:
		recurse(node->expr, ok);
		return *ok;
	case AST_NODE_DECL_FUNC:
		symtab_reset();
		symtab_enter();
		for (struct ast_node *head = node->decl; head; head = head->next) {
			lk_assert(head->identifier.sv.s, "we always have an identifier for declaration");

			head->symtab = symtab_insert(
				head->identifier,
				false,
				head->external,
				&head->type
			);
		}
		recurse(node->stmt, ok);
		symtab_close();
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_DECL_FUNC_PARAM:
		return *ok;
	case AST_NODE_STMT_LIST:
		symtab_enter();
		recurse(node->stmt, ok);
		symtab_close();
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
	{
		struct symtab *symtab = {};
		if (symtab_find_scope_local(node->identifier.sv, &symtab)) {
			diag_token_error(node->identifier, "variable {} already declared");
			diag_token_note(symtab->token, "duplicated declaration is here");
			goto fail;
		} else {
			node->symtab = symtab_insert(
				node->identifier,
				false,
				node->external,
				&node->type
			);
		}
		recurse(node->expr, ok);
		recurse(node->next, ok);
		return *ok;
	}
	case AST_NODE_STMT_EXPR:
		recurse(node->expr, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_IF:
	{
		recurse(node->expr_cond, ok);
		recurse(node->t_stmt, ok);
		recurse(node->f_stmt, ok);
		recurse(node->next, ok);
		return *ok;
	}
	case AST_NODE_STMT_LOOP:
	{
		recurse(node->expr_cond, ok);
		recurse(node->expr_updt, ok);
		recurse(node->t_stmt, ok);
		recurse(node->f_stmt, ok);
		recurse(node->next, ok);
		return *ok;
	}
	case AST_NODE_EXPR_VAR:
	{
		if (!symtab_find_scope_full(node->identifier.sv, &node->symtab)) {
			diag_token_error(node->identifier, "variable {} not declared");
			goto fail;
		}
		return *ok;
	}
	case AST_NODE_EXPR_LIT_NUM:
		return *ok;
	case AST_NODE_EXPR_CALL:
		if (!symtab_find_scope_full(node->identifier.sv, &node->symtab)) {
			diag_token_error(node->identifier, "function {} not declared");
			goto fail;
		}
		for (struct ast_node *head = node->expr; head; head = head->next)
			recurse(head, ok);
		return *ok;
	case AST_NODE_EXPR_UN_PRE_NEG:
	case AST_NODE_EXPR_UN_PRE_INC:
	case AST_NODE_EXPR_UN_PRE_DEC:
	case AST_NODE_EXPR_UN_POST_INC:
	case AST_NODE_EXPR_UN_POST_DEC:
		return recurse(node->expr, ok);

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
	lk_unreachable();
fail:
	return *ok = false;
skip:
	return *ok;
}


