#define  RXCOMM_DLL_NAME    "RXCOMM"

#define  BIN2BYTE     1
#define  BIN2SHORT    2
#define  BIN2USHORT   3
#define  BIN2LONG     4
#define  BIN2ULONG    5
#define  OCT2BYTE     6
#define  OCT2SHORT    7
#define  OCT2USHORT   8
#define  OCT2LONG     9
#define  OCT2ULONG   10
#define  DEC2BYTE    11
#define  DEC2SHORT   12
#define  DEC2USHORT  13
#define  DEC2LONG    14
#define  DEC2ULONG   15
#define  HEX2BYTE    16
#define  HEX2SHORT   17
#define  HEX2USHORT  18
#define  HEX2LONG    19
#define  HEX2ULONG   20
#define  DEC2HANDLE  99

typedef struct _RXCOMDEV {
	struct _RXCOMDEV *	next;
	HANDLE				handle;
} RXCOMDEV;