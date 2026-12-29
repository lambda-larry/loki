#include "loki.h"
#include "lex.h"

static const int op_prec[TT_LAST] = {
	[TT_COMMA]             = 01,
	[TT_EQUAL]             = 05,
	[TT_PLUSEQUAL]         = 05,
	[TT_LTLTEQUAL]         = 05,
	[TT_LTLTPLUSEQUAL]     = 05,
	[TT_LTLTMINUSEQUAL]    = 05,
	[TT_GTGTPLUSEQUAL]     = 05,
	[TT_GTGTMINUSEQUAL]    = 05,
	[TT_MINUSEQUAL]        = 05,
	[TT_ASTERISKEQUAL]     = 05,
	[TT_SLASHPLUSEQUAL]    = 05,
	[TT_SLASHMINUSEQUAL]   = 05,
	[TT_PERCENTPLUSEQUAL]  = 05,
	[TT_PERCENTMINUSEQUAL] = 05,
	[TT_AMPEQUAL]          = 05,
	[TT_BAREQUAL]          = 05,
	[TT_CARETEQUAL]        = 05,
	[TT_BARBAR]            = 10,
	[TT_AMPAMP]            = 20,
	[TT_BAR]               = 30,
	[TT_CARET]             = 40,
	[TT_AMP]               = 50,
	[TT_EQUALEQUAL]        = 60,
	[TT_BANGEQUAL]         = 60,
	[TT_LT_EQUAL_MINUS]    = 65,
	[TT_LT_EQUAL_PLUS]     = 65,
	[TT_GT_EQUAL_MINUS]    = 65,
	[TT_GT_EQUAL_PLUS]     = 65,
	[TT_GT_MINUS]          = 65,
	[TT_GT_PLUS]           = 65,
	[TT_LT_MINUS]          = 65,
	[TT_LT_PLUS]           = 65,
	[TT_LTLT]              = 70,
	[TT_LTLTPLUS]          = 70,
	[TT_LTLTMINUS]         = 70,
	[TT_GTGTPLUS]          = 70,
	[TT_GTGTMINUS]         = 70,
	[TT_PLUS]              = 75,
	[TT_MINUS]             = 75,
	[TT_ASTERISK]          = 80,
	[TT_SLASHPLUS]         = 80,
	[TT_SLASHMINUS]        = 80,
	[TT_PERCENTPLUS]       = 80,
	[TT_PERCENTMINUS]      = 80,
};


static bool
parse_peek(struct lex lexer, struct token *token)
{
	return lex(&lexer, token);
}

static bool
parse_advance(struct lex *lexer)
{
	return lex(lexer, &(struct token){});
}

static bool
parse_expect(struct lex *lexer, struct token *token, enum token_type type, const char *expect)
{
	if (!lex(lexer, token)) {
		diag_token_error(*token, "Unexpected EOF");
		return false;
	}

	if (token->type != type) {
		if (expect)
			diag_token_error(*token, "Expected %s, got {}", expect);
		return false;
	}

	return true;
}

static size_t g_nodes_cnt = 0;
static struct ast_node g_nodes[512];

#define ast_node_alloc(type, ...) ((g_nodes[g_nodes_cnt] = (struct ast_node){ .kind = type, __VA_ARGS__ }), &g_nodes[g_nodes_cnt++])

extern bool parse_expr(struct lex *lex, int precedence, struct ast_node **ret);

extern bool
parse_expr_factor(struct lex *lex, struct ast_node **ret)
{
	size_t node_chkp = g_nodes_cnt;
	struct lex lexer = *lex;

	struct ast_node *expr_ret = {};

	struct token token = {};
	if (!parse_peek(lexer, &token))
		goto fail;

	switch (token.type) {
	case TT_LPAREN:
		parse_advance(&lexer);
		if (false == parse_expr(&lexer, 0, &expr_ret))
			goto fail;
		if (!parse_expect(&lexer, &(struct token){}, TT_RPAREN, ")"))
			goto fail;
		break;
	case TT_LIT_NUM:
		expr_ret = ast_node_alloc(AST_NODE_EXPR_LIT_NUM, .lex_begin = lexer, .literal = token);
		expr_ret->lex_end = lexer;
		parse_advance(&lexer);
		break;
	case TT_IDENT:
		expr_ret = ast_node_alloc(AST_NODE_EXPR_VAR, .lex_begin = lexer, .identifier = token);
		parse_advance(&lexer);
		if (!parse_peek(lexer, &token))
			break;

		if (TT_LPAREN == token.type) {
			parse_advance(&lexer);
			struct ast_node **head = &expr_ret->expr;

			if (!parse_peek(lexer, &token))
				goto fail;

			switch (token.type) {
			case TT_RPAREN:
				expr_ret->lex_end = lexer;
				parse_advance(&lexer);
				break;
			default:
next_arg:
				if (!parse_expr(&lexer, op_prec[TT_COMMA] + 1, head))
					goto fail;

				if (!parse_peek(lexer, &token))
					goto fail;

				switch (token.type) {
				default:
					goto fail;
				case TT_COMMA:
					parse_advance(&lexer);
					head = &(*head)->next;
					goto next_arg;
				case TT_RPAREN:
					expr_ret->lex_end = lexer;
					parse_advance(&lexer);
					break;
				}
			}

			expr_ret->kind = AST_NODE_EXPR_CALL;
		}

		break;
	case TT_PLUS:
		parse_advance(&lexer);
		if (false == parse_expr_factor(&lexer, &expr_ret))
			goto fail;
		break;
	case TT_PLUSPLUS:
		parse_advance(&lexer);
		expr_ret = ast_node_alloc(AST_NODE_EXPR_UN_PRE_INC,  .lex_begin = lexer);
		if (false == parse_expr_factor(&lexer, &expr_ret->expr))
			goto fail;
		break;
	case TT_MINUSMINUS:
		parse_advance(&lexer);
		expr_ret = ast_node_alloc(AST_NODE_EXPR_UN_PRE_DEC,  .lex_begin = lexer);
		if (false == parse_expr_factor(&lexer, &expr_ret->expr))
			goto fail;
		break;
	case TT_MINUS:
		parse_advance(&lexer);
		expr_ret = ast_node_alloc(AST_NODE_EXPR_UN_PRE_NEG,  .lex_begin = lexer);
		if (false == parse_expr_factor(&lexer, &expr_ret->expr))
			goto fail;
		break;
	default: goto fail;
	}

	expr_ret->lex_end = lexer;

	while (parse_peek(lexer, &token))
factor_postfix:
	{
		switch (token.type) {
		case TT_PLUSPLUS:
			expr_ret = ast_node_alloc(AST_NODE_EXPR_UN_POST_INC, .lex_begin = lexer, .expr = expr_ret);
			expr_ret->lex_end = lexer;
			parse_advance(&lexer);
			continue;
		case TT_MINUSMINUS:
			expr_ret = ast_node_alloc(AST_NODE_EXPR_UN_POST_DEC, .lex_begin = lexer, .expr = expr_ret);
			expr_ret->lex_end = lexer;
			parse_advance(&lexer);
			continue;
		default:
		}
		break;
	}

	*lex = lexer;
	*ret = expr_ret;
	return true;

fail:
	g_nodes_cnt = node_chkp;
	*ret = nullptr;
	return false;
}

extern bool
parse_expr(struct lex *lex, int precedence, struct ast_node **ret)
{
	size_t node_chkp = g_nodes_cnt;
	struct lex lexer = *lex;

	struct ast_node *lhs_expr = {};
	if (false == parse_expr_factor(&lexer, &lhs_expr))
		goto fail;

	static const bool is_op_bin[TT_LAST] = {
		[TT_COMMA]             = true,
		[TT_EQUALEQUAL]        = true,
		[TT_BANGEQUAL]         = true,
		[TT_AMP]               = true,
		[TT_BAR]               = true,
		[TT_CARET]             = true,
		[TT_BARBAR]            = true,
		[TT_AMPAMP]            = true,
		[TT_LTLT]              = true,
		[TT_LTLTPLUS]          = true,
		[TT_LTLTMINUS]         = true,
		[TT_GTGTPLUS]          = true,
		[TT_GTGTMINUS]         = true,
		[TT_LT_EQUAL_MINUS]    = true,
		[TT_LT_EQUAL_PLUS]     = true,
		[TT_GT_EQUAL_MINUS]    = true,
		[TT_GT_EQUAL_PLUS]     = true,
		[TT_GT_MINUS]          = true,
		[TT_GT_PLUS]           = true,
		[TT_LT_MINUS]          = true,
		[TT_LT_PLUS]           = true,
		[TT_EQUAL]             = true,
		[TT_PLUS]              = true,
		[TT_MINUS]             = true,
		[TT_ASTERISK]          = true,
		[TT_SLASHPLUS]         = true,
		[TT_SLASHMINUS]        = true,
		[TT_PERCENTPLUS]       = true,
		[TT_PERCENTMINUS]      = true,
		[TT_PLUSEQUAL]         = true,
		[TT_LTLTEQUAL]         = true,
		[TT_LTLTPLUSEQUAL]     = true,
		[TT_LTLTMINUSEQUAL]    = true,
		[TT_GTGTPLUSEQUAL]     = true,
		[TT_GTGTMINUSEQUAL]    = true,
		[TT_MINUSEQUAL]        = true,
		[TT_ASTERISKEQUAL]     = true,
		[TT_SLASHPLUSEQUAL]    = true,
		[TT_SLASHMINUSEQUAL]   = true,
		[TT_PERCENTPLUSEQUAL]  = true,
		[TT_PERCENTMINUSEQUAL] = true,
		[TT_AMPEQUAL]          = true,
		[TT_BAREQUAL]          = true,
		[TT_CARETEQUAL]        = true,
	};

	static const bool is_left_assoc[TT_LAST] = {
		[TT_COMMA]          = true,
		[TT_EQUALEQUAL]     = true,
		[TT_BANGEQUAL]      = true,
		[TT_AMP]            = true,
		[TT_BAR]            = true,
		[TT_CARET]          = true,
		[TT_BARBAR]         = true,
		[TT_AMPAMP]         = true,
		[TT_LTLT]           = true,
		[TT_LTLTPLUS]       = true,
		[TT_LTLTMINUS]      = true,
		[TT_GTGTPLUS]       = true,
		[TT_GTGTMINUS]      = true,
		[TT_LT_EQUAL_MINUS] = true,
		[TT_LT_EQUAL_PLUS]  = true,
		[TT_GT_EQUAL_MINUS] = true,
		[TT_GT_EQUAL_PLUS]  = true,
		[TT_GT_MINUS]       = true,
		[TT_GT_PLUS]        = true,
		[TT_LT_MINUS]       = true,
		[TT_LT_PLUS]        = true,
		[TT_PLUS]           = true,
		[TT_MINUS]          = true,
		[TT_ASTERISK]       = true,
		[TT_SLASHPLUS]      = true,
		[TT_SLASHMINUS]     = true,
		[TT_PERCENTPLUS]    = true,
		[TT_PERCENTMINUS]   = true,
	};

	struct token token = {};
	parse_peek(lexer, &token);
	while (parse_peek(lexer, &token) && is_op_bin[token.type] && op_prec[token.type] >= precedence) {
		static const enum ast_node_kind tok_to_ast[TT_LAST] = {
			[TT_AMP]               = AST_NODE_EXPR_BIN_BAND,
			[TT_BAR]               = AST_NODE_EXPR_BIN_BOR,
			[TT_CARET]             = AST_NODE_EXPR_BIN_BXOR,
			[TT_BARBAR]            = AST_NODE_EXPR_BIN_LOR,
			[TT_AMPAMP]            = AST_NODE_EXPR_BIN_LAND,
			[TT_EQUALEQUAL]        = AST_NODE_EXPR_BIN_EQ,
			[TT_BANGEQUAL]         = AST_NODE_EXPR_BIN_NE,
			[TT_LTLT]              = AST_NODE_EXPR_BIN_XLSHIFT,
			[TT_LTLTPLUS]          = AST_NODE_EXPR_BIN_XLSHIFT,
			[TT_LTLTMINUS]         = AST_NODE_EXPR_BIN_XLSHIFT,
			[TT_GTGTPLUS]          = AST_NODE_EXPR_BIN_SRSHIFT,
			[TT_GTGTMINUS]         = AST_NODE_EXPR_BIN_URSHIFT,
			[TT_LT_EQUAL_MINUS]    = AST_NODE_EXPR_BIN_SLE,
			[TT_LT_EQUAL_PLUS]     = AST_NODE_EXPR_BIN_ULE,
			[TT_GT_EQUAL_MINUS]    = AST_NODE_EXPR_BIN_SGE,
			[TT_GT_EQUAL_PLUS]     = AST_NODE_EXPR_BIN_UGE,
			[TT_GT_MINUS]          = AST_NODE_EXPR_BIN_SGT,
			[TT_GT_PLUS]           = AST_NODE_EXPR_BIN_UGT,
			[TT_LT_MINUS]          = AST_NODE_EXPR_BIN_SLT,
			[TT_LT_PLUS]           = AST_NODE_EXPR_BIN_ULT,
			[TT_EQUAL]             = AST_NODE_EXPR_BIN_ASS,
			[TT_PLUS]              = AST_NODE_EXPR_BIN_ADD,
			[TT_MINUS]             = AST_NODE_EXPR_BIN_SUB,
			[TT_ASTERISK]          = AST_NODE_EXPR_BIN_MUL,
			[TT_SLASHPLUS]         = AST_NODE_EXPR_BIN_SDIV,
			[TT_SLASHMINUS]        = AST_NODE_EXPR_BIN_UDIV,
			[TT_PERCENTPLUS]       = AST_NODE_EXPR_BIN_SMOD,
			[TT_PERCENTMINUS]      = AST_NODE_EXPR_BIN_UMOD,
			[TT_COMMA]             = AST_NODE_EXPR_BIN_SEQ,
			[TT_PLUSEQUAL]         = AST_NODE_EXPR_BIN_COMP_ADD,
			[TT_MINUSEQUAL]        = AST_NODE_EXPR_BIN_COMP_SUB,
			[TT_LTLTEQUAL]         = AST_NODE_EXPR_BIN_COMP_XLSHIFT,
			[TT_LTLTPLUSEQUAL]     = AST_NODE_EXPR_BIN_COMP_XLSHIFT,
			[TT_LTLTMINUSEQUAL]    = AST_NODE_EXPR_BIN_COMP_XLSHIFT,
			[TT_GTGTPLUSEQUAL]     = AST_NODE_EXPR_BIN_COMP_SRSHIFT,
			[TT_GTGTMINUSEQUAL]    = AST_NODE_EXPR_BIN_COMP_URSHIFT,
			[TT_ASTERISKEQUAL]     = AST_NODE_EXPR_BIN_COMP_MUL,
			[TT_SLASHPLUSEQUAL]    = AST_NODE_EXPR_BIN_COMP_SDIV,
			[TT_SLASHMINUSEQUAL]   = AST_NODE_EXPR_BIN_COMP_UDIV,
			[TT_PERCENTPLUSEQUAL]  = AST_NODE_EXPR_BIN_COMP_SMOD,
			[TT_PERCENTMINUSEQUAL] = AST_NODE_EXPR_BIN_COMP_UMOD,
			[TT_AMPEQUAL]          = AST_NODE_EXPR_BIN_COMP_BAND,
			[TT_BAREQUAL]          = AST_NODE_EXPR_BIN_COMP_BOR,
			[TT_CARETEQUAL]        = AST_NODE_EXPR_BIN_COMP_BXOR,
		};
		lhs_expr = ast_node_alloc(tok_to_ast[token.type], .lex_begin = lexer, .lhs = lhs_expr);

		parse_advance(&lexer);
		if (!parse_expr(&lexer, op_prec[token.type] + is_left_assoc[token.type], &lhs_expr->rhs))
			break;
	}

	*lex = lexer;
	*ret = lhs_expr;
	return true;

fail:
	g_nodes_cnt = node_chkp;
	*ret = nullptr;
	return false;
}

extern bool
parse_stmt_ret(struct lex *lex, struct ast_node **ret)
{
	size_t node_chkp = g_nodes_cnt;
	struct lex lexer = *lex;
	struct ast_node *stmt_ret = ast_node_alloc(AST_NODE_STMT_RET, .lex_begin = lexer);

	if (!parse_expect(&lexer, &(struct token){}, TT_KW_RETURN, "return"))
		goto fail;

	if (!parse_expr(&lexer, 0, &stmt_ret->expr))
		goto fail;

	stmt_ret->lex_end = lexer;
	if (!parse_expect(&lexer, &(struct token){}, TT_SEMICOLON, ";"))
		goto fail;

	*lex = lexer;
	*ret = stmt_ret;
	return true;

fail:
	g_nodes_cnt = node_chkp;
	*ret = nullptr;
	return false;
}

extern bool
parse_stmt_if(struct lex *lex, struct ast_node **ret)
{
	size_t node_chkp = g_nodes_cnt;
	struct lex lexer = *lex;
	struct ast_node *if_ret = ast_node_alloc(AST_NODE_STMT_IF, .lex_begin = lexer);

	struct token token = {};
	if (!parse_peek(lexer, &token))
		goto fail;

	switch (token.type) {
	default: goto fail;
	case TT_KW_IF:
		parse_advance(&lexer);
		if (!parse_expr(&lexer, 0, &if_ret->expr_cond))
			goto fail;

		if (!parse_stmt_list(&lexer, &if_ret->t_stmt))
			goto fail;

		if (!parse_peek(lexer, &token))
			goto fail;

		if (TT_KW_ELSE == token.type) {
			parse_advance(&lexer);

			if (!parse_peek(lexer, &token))
				goto fail;
			if (TT_KW_IF == token.type) {
				if (!parse_stmt_if(&lexer, &if_ret->f_stmt))
					goto fail;
			} else if (TT_KW_LOOP == token.type) {
				if (!parse_stmt_loop(&lexer, &if_ret->f_stmt))
					goto fail;
			} else if (TT_LBRACE == token.type) {
				if (!parse_stmt_list(&lexer, &if_ret->f_stmt))
					goto fail;
			}
		}

	}


	*lex = lexer;
	*ret = if_ret;
	return true;

fail:
	g_nodes_cnt = node_chkp;
	*ret = nullptr;
	return false;
}

extern bool
parse_stmt_loop(struct lex *lex, struct ast_node **ret)
{
	size_t node_chkp = g_nodes_cnt;
	struct lex lexer = *lex;
	struct ast_node *loop_ret = ast_node_alloc(AST_NODE_STMT_LOOP, .lex_begin = lexer);

	struct token token = {};
	if (!parse_peek(lexer, &token))
		goto fail;

	switch (token.type) {
	default: goto fail;
	case TT_KW_LOOP:
		parse_advance(&lexer);
		if (!parse_expr(&lexer, 0, &loop_ret->expr_cond))
			goto fail;

		if (!parse_peek(lexer, &token))
			goto fail;

		switch (token.type) {
		default: goto fail;
		case TT_SEMICOLON:
			parse_advance(&lexer);
			if (!parse_expr(&lexer, 0, &loop_ret->expr_updt))
				goto fail;

			[[fallthrough]];
		case TT_LBRACE:
			if (!parse_stmt_list(&lexer, &loop_ret->t_stmt))
				goto fail;
		}


		if (!parse_peek(lexer, &token))
			goto fail;

		if (TT_KW_ELSE == token.type) {
			parse_advance(&lexer);

			if (!parse_peek(lexer, &token))
				goto fail;
			if (TT_KW_IF == token.type) {
				if (!parse_stmt_if(&lexer, &loop_ret->f_stmt))
					goto fail;
			} else if (TT_KW_LOOP == token.type) {
				if (!parse_stmt_loop(&lexer, &loop_ret->f_stmt))
					goto fail;
			} else if (TT_LBRACE == token.type) {
				if (!parse_stmt_list(&lexer, &loop_ret->f_stmt))
					goto fail;
			}
		}

	}

	*lex = lexer;
	*ret = loop_ret;
	return true;

fail:
	g_nodes_cnt = node_chkp;
	*ret = nullptr;
	return false;
}

extern bool
parse_stmt_list(struct lex *lex, struct ast_node **ret)
{
	size_t node_chkp = g_nodes_cnt;
	struct lex lexer = *lex;

	struct ast_node *stmt_list = ast_node_alloc(AST_NODE_STMT_LIST, .lex_begin = lexer);

	if (!parse_expect(&lexer, &(struct token){}, TT_LBRACE, "{"))
		goto fail;

	struct ast_node **head = &stmt_list->stmt;
	for (struct token token = {}; parse_peek(lexer, &token) && TT_RBRACE != token.type; head = &(*head)->next) {
		if (!parse_stmt(&lexer, head))
			goto fail;
	}

	stmt_list->lex_end = lexer;
	if (!parse_expect(&lexer, &(struct token){}, TT_RBRACE, "}"))
		goto fail;

	*lex = lexer;
	*ret = stmt_list;
	return true;

fail:
	g_nodes_cnt = node_chkp;
	*ret = nullptr;
	return false;
}

extern bool
parse_stmt_break(struct lex *lex, struct ast_node **ret)
{
	size_t node_chkp = g_nodes_cnt;
	struct lex lexer = *lex;
	struct ast_node *break_ret = ast_node_alloc(AST_NODE_STMT_BREAK, .lex_begin = lexer);

	if (!parse_expect(&lexer, &(struct token){}, TT_KW_BREAK, "break"))
		goto fail;

	break_ret->lex_end = lexer;
	if (!parse_expect(&lexer, &(struct token){}, TT_SEMICOLON, ";"))
		goto fail;

	*lex = lexer;
	*ret = break_ret;
	return true;

fail:
	g_nodes_cnt = node_chkp;
	*ret = nullptr;
	return false;
}

extern bool
parse_stmt_continue(struct lex *lex, struct ast_node **ret)
{
	size_t node_chkp = g_nodes_cnt;
	struct lex lexer = *lex;
	struct ast_node *continue_ret = ast_node_alloc(AST_NODE_STMT_CONTINUE, .lex_begin = lexer);

	if (!parse_expect(&lexer, &(struct token){}, TT_KW_CONTINUE, "continue"))
		goto fail;

	continue_ret->lex_end = lexer;
	if (!parse_expect(&lexer, &(struct token){}, TT_SEMICOLON, ";"))
		goto fail;

	*lex = lexer;
	*ret = continue_ret;
	return true;

fail:
	g_nodes_cnt = node_chkp;
	*ret = nullptr;
	return false;
}

extern bool
parse_stmt(struct lex *lex, struct ast_node **ret)
{
	size_t node_chkp = g_nodes_cnt;
	struct lex lexer = *lex;

	struct token token = {};
	if (!parse_peek(lexer, &token))
		goto fail;

	struct ast_node *stmt = {};
	switch (token.type) {
	case TT_LBRACE:      return parse_stmt_list(lex, ret);
	case TT_KW_RETURN:   return parse_stmt_ret(lex,  ret);
	case TT_KW_IF:       return parse_stmt_if(lex,   ret);
	case TT_KW_LOOP:     return parse_stmt_loop(lex, ret);
	case TT_KW_BREAK:    return parse_stmt_break(lex, ret);
	case TT_KW_CONTINUE: return parse_stmt_continue(lex, ret);
	case TT_IDENT:

		stmt = ast_node_alloc(AST_NODE_STMT_DECL_VAR, .lex_begin = lexer);
		if (!parse_expect(&lexer, &stmt->type_identifier, TT_IDENT, nullptr))
			goto fail;

		if (!parse_expect(&lexer, &stmt->identifier, TT_IDENT, nullptr))
			goto try_expr;

		if (!parse_peek(lexer, &token))
			goto fail;

		switch (token.type) {
		default: goto fail;
		case TT_EQUAL:
			parse_advance(&lexer);
			if (!parse_expr(&lexer, 0, &stmt->expr))
				goto fail;
			break;
		case TT_SEMICOLON: break;
		}

		stmt->lex_end = lexer;
		if (!parse_expect(&lexer, &(struct token){}, TT_SEMICOLON, ";"))
			goto fail;
		goto success;
	default:
		if (0) {
try_expr:
			g_nodes_cnt = node_chkp;
			lexer     = *lex;
		}
		stmt = ast_node_alloc(AST_NODE_STMT_EXPR, .lex_begin = lexer);
		struct ast_node *expr = {};
		if (!parse_expr(&lexer, 0, &expr))
			goto fail;

		stmt->expr = expr;
		stmt->lex_end = lexer;

		if (!parse_expect(&lexer, &(struct token){}, TT_SEMICOLON, ";"))
			goto fail;

		goto success;
	}

success:

	*lex = lexer;
	*ret = stmt;
	return true;

fail:
	g_nodes_cnt = node_chkp;
	*ret = nullptr;
	return false;
}

extern bool
parse_decl_func(struct lex *lex, struct ast_node **ret)
{
	size_t node_chkp = g_nodes_cnt;
	struct lex lexer = *lex;
	struct ast_node *decl_func = ast_node_alloc(AST_NODE_DECL_FUNC, .lex_begin = lexer);

	struct token token = {};
	if (!parse_peek(lexer, &token))
		goto fail;

	switch (token.type) {
	case TT_KW_EXTERN:
		parse_advance(&lexer);
		decl_func->external = true;
		break;
	case TT_KW_STATIC:
		parse_advance(&lexer);
		decl_func->external = false;
		break;
	default:
		goto fail;
	}

	if (!parse_expect(&lexer, &decl_func->type_identifier, TT_IDENT, "identifier"))
		goto fail;

	if (!parse_expect(&lexer, &decl_func->identifier, TT_IDENT, "identifier"))
		goto fail;

	if (!parse_expect(&lexer, &(struct token){}, TT_LPAREN, "(")) goto fail;

	if (!parse_peek(lexer, &token))
		goto fail;

	if (TT_RPAREN != token.type) {
		struct ast_node **head = &decl_func->decl;
		struct ast_node *decl_param;
next_arg:
		if (!parse_peek(lexer, &token))
			goto fail;

		decl_param = ast_node_alloc(AST_NODE_DECL_FUNC_PARAM, .lex_begin = lexer);
		if (TT_IDENT != token.type)
			goto fail;

		if (!parse_expect(&lexer, &decl_param->type_identifier, TT_IDENT, "identifier"))
			goto fail;

		if (!parse_expect(&lexer, &decl_param->identifier, TT_IDENT, "identifier"))
			goto fail;


		if (!parse_peek(lexer, &token))
			goto fail;

		switch (token.type) {
		case TT_COMMA:
			parse_advance(&lexer);
			*head = decl_param;
			head = &decl_param->next;
			goto next_arg;
		case TT_RPAREN:
			parse_advance(&lexer);
			*head = decl_param;
			head = &decl_param->next;
			break;
		default: goto fail;
		}


	} else {
		if (!parse_expect(&lexer, &(struct token){}, TT_RPAREN, ")"))
			goto fail;
	}


	if (!parse_peek(lexer, &token))
		goto fail;

	switch (token.type) {
	default:
		diag_token_error(token, "expected semicolon or left-brace, got '{}' instead", token);
		goto fail;
	case TT_SEMICOLON:
		decl_func->lex_end = lexer;
		parse_advance(&lexer);
		break;
	case TT_LBRACE:
		if (!parse_stmt_list(&lexer, &decl_func->stmt))
			goto fail;
	}

	*lex = lexer;
	*ret = decl_func;
	return true;

fail:
	g_nodes_cnt = node_chkp;
	*ret = nullptr;
	return false;
}

extern bool
parse_decl_gvar(struct lex *lex, struct ast_node **ret)
{
	size_t node_chkp = g_nodes_cnt;
	struct lex lexer = *lex;
	struct ast_node *decl_gvar = ast_node_alloc(AST_NODE_DECL_GVAR, .lex_begin = lexer);

	struct token token = {};
	if (!parse_peek(lexer, &token))
		goto fail;

	switch (token.type) {
	case TT_KW_EXTERN:
		parse_advance(&lexer);
		decl_gvar->external = true;
		break;
	case TT_KW_STATIC:
		parse_advance(&lexer);
		decl_gvar->external = false;
		break;
	default:
		goto fail;
	}

	if (!parse_expect(&lexer, &decl_gvar->type_identifier, TT_IDENT, "identifier"))
		goto fail;

	if (!parse_expect(&lexer, &decl_gvar->identifier, TT_IDENT, "identifier"))
		goto fail;

	if (!parse_peek(lexer, &token))
		goto fail;

	switch (token.type) {
	default: goto fail;
	case TT_EQUAL:
		parse_advance(&lexer);

		if (!parse_expr(&lexer, 0, &decl_gvar->expr))
			goto fail;

		[[fallthrough]];
	case TT_SEMICOLON:
		decl_gvar->lex_end = lexer;
		if (!parse_expect(&lexer, &(struct token){}, TT_SEMICOLON, ";"))
			goto fail;

		break;
	}


	*lex = lexer;
	*ret = decl_gvar;
	return true;

fail:
	g_nodes_cnt = node_chkp;
	*ret = nullptr;
	return false;
}

extern bool
parse_module(struct lex *lex, struct ast_node **ret)
{
	size_t node_chkp = g_nodes_cnt;
	struct lex lexer = *lex;
	struct ast_node *module = ast_node_alloc(AST_NODE_MODULE, .lex_begin = lexer);

	struct token token = {};
	for (struct ast_node **head = &module->decl; parse_peek(lexer, &token); head = &(*head)->next) {

		struct lex l = lexer;

		switch (token.type) {
		default: goto fail;
		case TT_KW_EXTERN:
		case TT_KW_STATIC:
			parse_advance(&l);
			if (!parse_peek(l, &token))
				goto fail;
			break;
		}

		switch (token.type) {
		default: goto fail;
		case TT_IDENT:
			parse_advance(&l);
			if (!parse_peek(l, &token))
				goto fail;
			break;
		}

		switch (token.type) {
		default: goto fail;
		case TT_IDENT:
			parse_advance(&l);
			if (!parse_peek(l, &token))
				goto fail;
			break;
		}

		switch (token.type) {
		case TT_LPAREN:
			if (!parse_decl_func(&lexer, head))
				goto fail;
			break;
		default:
			if (!parse_decl_gvar(&lexer, head))
				goto fail;
			break;
		}

		module->lex_end = (*head)->lex_end;
	}


	*lex = lexer;
	*ret = module;
	return true;

fail:
	g_nodes_cnt = node_chkp;
	*ret = nullptr;
	return false;
}
