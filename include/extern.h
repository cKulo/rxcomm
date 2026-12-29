/* win32init.c */
extern CHAR	IsReginald;
extern void	deregister_funcs(const char *);
extern int		register_funcs(void);

extern APIRET (APIENTRY *RexxVariablePoolA)(PSHVBLOCK);
extern APIRET (APIENTRY *RexxRegisterFunctionDllA)(PSZ, PSZ, PSZ);
extern APIRET (APIENTRY *RexxDeregisterFunctionA)(PSZ);
extern PVOID  (APIENTRY *RexxAllocateMemoryA)(ULONG);
extern APIRET (APIENTRY *RexxFreeMemoryA)(PVOID);
extern APIRET (APIENTRY *RexxRaiseConditionA)(ULONG, ULONG, CONST CHAR *, CONST CHAR *);

/* RxComm.c */
extern const char LoadFuncsName[];
extern const char LibName[];
extern const char FncTable[];
extern RXCOMDEV * RxcommHandles;