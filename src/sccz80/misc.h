/* misc.c */
extern void prefix(void);
extern int copy_fit(char *dst, size_t cap, const char *src);
extern void changesuffix(char *name, size_t cap, const char *suffix);
extern void host_fatal(const char *message, int abort_compile);
extern void enter_paren_nest(void);
extern void leave_paren_nest(void);
extern void enter_call_nest(void);
extern void leave_call_nest(void);
extern void enter_stmt_nest(void);
extern void leave_stmt_nest(void);
extern void enter_heira_nest(void);
extern void leave_heira_nest(void);
extern void initstack(void);
extern Type *retrstk(char *flags);
extern int addstk(LVALUE *lval);
extern const char *get_section_name(const char *namespace, const char *section);
extern int stkcount;
