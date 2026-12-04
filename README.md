# FAT32 File System Utility

A user-space, shell-like program that mounts a FAT32 image file and lets the user
inspect and change it with simple commands (`info`, `cd`, `ls`, `mkdir`, `creat`,
`open`, `read`, `write`, `mv`, `rm`, ...) without corrupting the image.

> **Status:** Parts 1, 3 and 5 (Pragun) are implemented. Parts 2, 4 and 6 (Luis) are
> still stubs that print "not implemented yet". Until they land, `write` cannot be used
> (it needs `open`), and everything happens in the root directory (no `cd`).

## Group Members (Group 14)
- **Pragun Kapur**
- **Luis Dominguez**

## Division of Labor

### Part 1: Mounting the Image
- **Responsibilities**: Open and validate the image named on the command line, parse the
  boot sector (BPB), run the shell loop with the `[IMAGE]/[PATH]/>` prompt, and implement
  `info` and `exit`.
- **Assigned to**: Pragun Kapur

### Part 2: Navigation
- **Responsibilities**: `cd` and `ls`, keeping track of the current working directory.
- **Assigned to**: Luis Dominguez

### Part 3: Create
- **Responsibilities**: `mkdir` (allocates a cluster, writes `.` and `..`) and `creat`
  (0-byte file), growing the current directory when it is full.
- **Assigned to**: Pragun Kapur

### Part 4: Read
- **Responsibilities**: `open`, `close`, `lsof`, `lseek`, `read` and the open file table.
- **Assigned to**: Luis Dominguez

### Part 5: Update
- **Responsibilities**: `write` (writes at the file offset, allocating clusters as needed)
  and `mv` (rename, or move into a directory / `..`).
- **Assigned to**: Pragun Kapur

### Part 6: Delete
- **Responsibilities**: `rm` and `rmdir`, freeing clusters and directory entries.
- **Assigned to**: Luis Dominguez

### Extra Credit
- **Assigned to**: Pragun Kapur, Luis Dominguez

## File Listing
```
filesys/
│
├── src/
│   ├── main.c          # entry point, shell loop, command dispatch
│   ├── lexer.c         # reads input lines and splits them into tokens
│   ├── fat32.c         # image I/O, BPB parsing, cluster math, FAT read/write/allocate
│   ├── dir.c           # directory entries: names, lookup, iteration, add/remove
│   ├── openfile.c      # open file table lookups
│   ├── mount.c         # Part 1: mounting, info, exit
│   ├── navigation.c    # Part 2: cd, ls
│   ├── create.c        # Part 3: mkdir, creat
│   ├── read.c          # Part 4: open, close, lsof, lseek, read
│   ├── update.c        # Part 5: write, mv
│   └── delete.c        # Part 6: rm, rmdir
│
├── include/
│   ├── lexer.h
│   ├── fat32.h
│   ├── dir.h
│   ├── openfile.h
│   ├── filesys.h       # shell state shared by all commands
│   └── commands.h      # one function per command
│
├── README.md
└── Makefile
```

## How to Compile & Execute

### Requirements
- **Compiler**: `gcc` (C99), on Linux (e.g. linprog). No libraries beyond the C standard
  library.

### Compilation
```bash
make
```
This builds the executable `bin/filesys` (object files go in `obj/`). `make clean` removes
them.

### Execution
```bash
./bin/filesys fat32.img
```
or `make run IMAGE=fat32.img`. The program exits with an error message if the image does
not exist or is not a FAT32 image. Commands are typed at the prompt, for example
(once all parts are merged):
```
fat32.img/> info
fat32.img/> mkdir NEWDIR
fat32.img/> creat NOTES
fat32.img/> open NOTES -rw
fat32.img/> write NOTES "hello world"
fat32.img/> mv NOTES NEWDIR
fat32.img/> exit
```

## Bugs
- None known in Parts 1, 3 and 5. Parts 2, 4 and 6 are not implemented yet.

## Considerations
- Names are 1-11 characters (letters, digits and `! # $ % & ' ( ) - @ ^ _ \` { } ~`),
  have no extension, and are stored in upper case; lookups ignore case.
- `write` takes the text between the first and last `"` on the line, so the string may
  contain spaces. It writes exactly those bytes (no newline is added).
- Every FAT change is written to all FAT copies, and the FSInfo free-cluster count is
  kept up to date.
- A command checks its arguments, names and free space before it writes anything, so
  a rejected command leaves the image unchanged.
- `mv` refuses to move a file that is open, or a directory with an open file directly
  inside it. Moving a directory updates its `..` entry.
- Long-name (LFN) entries in the image are skipped; when a file that has them is renamed
  or moved, they are marked deleted so other systems show the new short name.
