#include "loki.h"
#include "qbe.h"

extern bool
analyze_loop(struct ast_node *node, struct ast_node *ctx, bool *ok)
{
	if (false == *ok)
		goto fail;
	if (nullptr == node)
		goto skip;

	set_recurse(analyze_loop);

	static i32 g_loop_cnt;

	switch (node->kind) {
	case AST_NODE_NONE: lk_assert(false, "unreachable code");
	case AST_NODE_MODULE:
		for (struct ast_node *head = node->decl; head; head = head->next)
			recurse(head, ctx, ok);
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_DECL_FUNC:
		g_loop_cnt = 0;
		recurse(node->stmt, ctx, ok);
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_DECL_FUNC_PARAM:
		return *ok;
	case AST_NODE_STMT_LIST:
		recurse(node->stmt, ctx, ok);
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_RET:
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_BREAK:
		if (nullptr == ctx) {
			struct token token = {};
			lex(&node->lex_begin, &token);
			diag_token_error(token, "cannot use break outside of loop");
			goto fail;
		} else {
			node->loop = ctx;
		}
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_CONTINUE:
		if (nullptr == ctx) {
			struct token token = {};
			lex(&node->lex_begin, &token);
			diag_token_error(token, "cannot use continue outside of loop");
			goto fail;
		} else {
			node->loop = ctx;
		}
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_DECL_VAR:
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_EXPR:
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_IF:
		recurse(node->t_stmt, ctx, ok);
		recurse(node->f_stmt, ctx, ok);
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_LOOP:
		node->id = ++g_loop_cnt;
		recurse(node->t_stmt, node, ok);
		recurse(node->f_stmt, node, ok);
		recurse(node->next,   ctx,  ok);
		return *ok;
	default:
		return *ok;
	case AST_NODE_LAST: lk_assert(false, "unreachable code");
	}
	lk_unreachable();
fail:
	return *ok = false;
skip:
	return *ok;
}
