/* The compiler option /J makes "char" unsigned under DOS, where the two types */
/* below are then the same one. Other compilers still tell them apart.         */
#ifdef UNIX
#define UCHAR char
#else
#define UCHAR unsigned char
#endif

struct _proglist;
struct _program;
struct _datum;
struct _symbol;

#ifdef VM
extern  HANDLE pascal inject(HANDLE new,HANDLE old,struct _bufinfo *b);
extern  HANDLE pascal init_line(int n);
extern  HANDLE pascal init_insert(HANDLE newline);
#else
extern  struct buf *pascal inject(struct buf *new,struct buf *old,struct _bufinfo *b);
extern  struct buf *pascal init_line(int n);
extern  struct buf *pascal init_insert(struct buf *newline);
#endif
extern  int pascal insert_line(void);
extern  int pascal get_text(int iflag,int c);
#ifdef VM
extern  int pascal split_line(HANDLE old_line);
#else
extern  int pascal split_line(struct buf *old_line);
#endif
extern  int pascal autoindent(void);
extern  int pascal QuoteChar(void);
extern  int pascal AppendLine(void);
extern  int pascal ToggleSevenBit(void);

#ifdef VM
extern  int pascal del_bkmk(HANDLE p);
#else
extern  int pascal del_bkmk(struct buf *p);
#endif
extern  int pascal go_bkmk(int c);
extern  int pascal _go_bookmark(int c);
extern  int pascal set_bkmk(void);
extern  int pascal _set_bookmark(int i);

extern  int pascal brace_match(void);
#ifdef VM
extern  HANDLE fwd_brace_match(int brace_char,UCHAR * *retpos, LINENUMBER *cln);
extern  HANDLE back_brace_match(int brace_char,UCHAR * *retpos, LINENUMBER *cln);
#else
extern  struct buf *fwd_brace_match(int brace_char,UCHAR * *retpos, LINENUMBER *cln);
extern  struct buf *back_brace_match(int brace_char,UCHAR * *retpos, LINENUMBER *cln);
#endif

extern  int pascal getbrk(void);
extern  int pascal rstbrk(void);
extern  int pascal setbrk(void);

extern  struct _bufinfo *pascal alloc_buffer(void);
extern  struct _bufinfo *pascal find_buffer(int id);
extern  struct _bufinfo *pascal find_bfname(UCHAR *name);
extern  struct _bufinfo *pascal next_buffer(struct _bufinfo *b);
extern  int pascal delete_buffer(int id);
extern  int pascal set_currbuf(int id);
extern  int pascal create_buffer(UCHAR *filename);
extern  MY_FILE *pascal BufferOpenFile(char *fname);
extern  int pascal show_buffer(int id);
extern  int pascal change_currfile_name(void);
extern  int pascal change_bufname(struct _bufinfo *b,UCHAR *fname);

extern  int pascal Cfunc_call(UCHAR *progname,int nargs);
extern  struct cfuncs *pascal find_Cfunc(UCHAR *name);

extern  int pascal abs_cursor_goto(int row,int col);
extern  int pascal cursor_goto(int row,int col);
extern  int pascal set_scr_col(COLNUMBER col);
extern  int pascal up(void);
extern  int pascal down(void);
extern  int pascal right(void);
extern  int pascal next_col(void);
extern  int pascal left(void);
extern  int pascal beg_of_line(void);
extern  int pascal end_of_line(void);
extern  int pascal home(void);
extern  int pascal go_bottom(void);
extern  int pascal go_firstline(void);
extern  int pascal go_lastline(void);
extern  int pascal GotoNextScreen(void);
extern  int pascal GotoPrevScreen(void);
extern  int pascal go_screen(int dir);
extern  int pascal fix_cursor(void);
extern  int pascal nextword(void);
extern  int pascal prev_word(void);
extern  int pascal next_para(void);
extern  int pascal prev_para(void);
extern  int pascal go_linenum(void);
extern  int pascal save_position(void);
extern  int pascal restore_position(int go_there);
extern  int pascal clear_positions(void);

extern  int pascal dostrap(void);
extern  int cdecl  trapbuf(UCHAR *minibuf,int len);

extern  int pascal DeleteLine(void);
#ifdef VM
extern  HANDLE pascal del_line(HANDLE hLine);
#else
extern  struct buf *pascal del_line(struct buf *line);
#endif
#ifdef VM
extern  int pascal free_buf(HANDLE p);
#else
extern  int pascal free_buf(struct buf *p);
#endif
extern  int pascal undo_lines(void);

extern  int pascal entab(UCHAR *str);

extern  struct my_iobuf *pascal my_open(UCHAR *filename,unsigned int mode);
extern  void pascal my_close(struct my_iobuf *f);
extern  int pascal my_filbuf(struct my_iobuf *f);
extern  UCHAR *pascal my_gets(UCHAR *buf,int maxlen,struct my_iobuf *f);
extern  int pascal my_read(int fd,UCHAR *rbuf,unsigned int size);

extern  int pascal help(void);
extern  int pascal show_help(struct my_iobuf *f);
extern  int pascal ShowVersion(void);

extern  int pascal self_insert(void);
extern  int pascal DeleteChar(void);
extern  int pascal Backspace(void);
extern  int pascal DeleteToEndOfLine(void);
extern  int pascal InsertString(UCHAR *str,int inserting);
extern  int pascal InsertMode(void);
extern  int pascal shift_left(UCHAR *line,int n,int pos);
extern  int pascal join_lines(void);
extern  int pascal del_word(void);

extern  int pascal kb(void);
extern  int pascal init_getbuf(void);
extern  int pascal nungetc(int c);
extern  int pascal nungets(UCHAR *s);
extern  int pascal ngetc(void);
extern  int pascal raw_ngetc(void);
extern  int pascal flush_savebuf(void);
extern  int pascal do_auto_backup(void);
extern  int pascal test_keyboard(void);
extern  int pascal print_shift_status(int);

extern  int pascal LoadMacro(void);
extern  int pascal load_default_macros(void);
extern  int pascal interpret(int starting_up,UCHAR *pname);
extern  int pascal ExecUserMacro(struct _proglist *p);
extern  struct _datum *pascal HookRun(int event);
extern  int cdecl  HookCreate(int event,UCHAR *progname);
extern  int cdecl  HookDelete(int event);
extern  int pascal do_maccall(UCHAR *cmdline,int funccode,int nargs);
extern  struct _datum *pascal exec_prog(struct _proglist *p);
extern  struct _datum *pascal express(int p);
extern  struct _symbol *pascal setvar(struct _symbol *sym,struct _datum *d);
extern  struct _symbol *pascal set_array_var(struct _symbol *sym,int index,struct _datum *d);
extern  int pascal index_check(int index);
extern  int pascal push(int type,int n,UCHAR *s);
extern  struct _datum *pascal pop(void);
extern  int pascal execerror(UCHAR *msg);
extern  int pascal set_keystroke(void);
extern  struct _proglist *pascal find_program(UCHAR *name);

extern  int pascal do_args(int funccode,int nargs);
extern  int pascal do_edfunc(int funccode,int nargs);
extern  int pascal p_atoi(struct _datum * *arglist);
extern  int pascal p_bell(struct _datum * *arglist);
extern  int pascal p_buf_modified(struct _datum * *arglist);
extern  int pascal p_change_option(struct _datum * *arglist);
extern  int pascal p_chr(struct _datum * *arglist);
extern  int pascal p_command(struct _datum * *arglist);
extern  int pascal p_currchar(struct _datum * *arglist);
extern  int pascal p_currcol(struct _datum * *arglist);
extern  int pascal p_currln(struct _datum * *arglist);
extern  int pascal p_currtext(struct _datum * *arglist);
extern  int pascal p_delete_file(struct _datum * *arglist);
extern  int pascal p_filename(struct _datum * *arglist);
extern  int pascal p_get_key_assignment(struct _datum * *arglist);
extern  int pascal p_get_rawchar(struct _datum * *arglist);
extern  int pascal p_getchar(struct _datum * *arglist);
extern  int pascal p_getbufnum(struct _datum * *arglist);
extern  int pascal p_getenv(struct _datum * *arglist);
extern  int pascal p_getstr(struct _datum * *arglist);
extern  int pascal p_index(struct _datum * *arglist);
extern  int pascal p_is_bof(struct _datum * *arglist);
extern  int pascal p_is_bol(struct _datum * *arglist);
extern  int pascal p_is_eof(struct _datum * *arglist);
extern  int pascal p_is_eol(struct _datum * *arglist);
extern  int pascal p_is_linemarked(struct _datum * *arglist);
extern  int pascal p_itoa(struct _datum * *arglist);
extern  int pascal p_lastln(struct _datum * *arglist);
extern  int pascal p_ltrim(struct _datum * *arglist);
extern  int pascal p_markcol(struct _datum * *arglist);
extern  int pascal p_markline(struct _datum * *arglist);
extern  int pascal p_message(struct _datum * *arglist);
extern  int pascal p_repstr(struct _datum * *arglist);
extern  int pascal p_rtrim(struct _datum * *arglist);
extern  int pascal p_search_str(struct _datum * *arglist);
extern  int pascal p_setpicknum(struct _datum * *arglist);
extern  int pascal p_setcol(struct _datum * *arglist);
extern  int pascal p_setcount(struct _datum * *arglist);
extern  int pascal p_setprompt(struct _datum * *arglist);
extern  int pascal p_set_winsize(struct _datum * *arglist);
extern  int pascal p_sprintf(struct _datum * *arglist);
extern  int pascal p_strcat(struct _datum * *arglist);
extern  int pascal p_strlen(struct _datum * *arglist);
extern  int pascal p_substr(struct _datum * *arglist);
extern  int pascal p_tabs(struct _datum * *arglist);
extern  int pascal p_tonum(struct _datum * *arglist);
extern  int pascal p_ungetc(struct _datum * *arglist);
extern  int pascal p_create_window(struct _datum * *arglist);
extern  int pascal p_attach_window(struct _datum * *arglist);
extern  int pascal p_set_wincolor(struct _datum * *arglist);
extern  int pascal p_get_winsize(struct _datum * *arglist);
extern  int pascal p_create_buf(struct _datum * *arglist);
extern  int pascal p_currbuf(struct _datum * *arglist);
extern  int pascal p_delete_buf(struct _datum * *arglist);
extern  int pascal p_find_buf(struct _datum * *arglist);
extern  int pascal p_next_buf(struct _datum * *arglist);
extern  int pascal p_setcurrbuf(struct _datum * *arglist);
extern  int pascal p_show_buf(struct _datum * *arglist);
extern  int pascal p_set_bufmod(struct _datum * *arglist);
extern  int pascal p_get_bufmod(struct _datum * *arglist);
extern  int pascal p_clear_pos(struct _datum * *arglist);
extern  int pascal p_restore_pos(struct _datum * *arglist);
extern  int pascal p_save_pos(struct _datum * *arglist);
extern  int pascal p_block_cmd(struct _datum * *arglist);
extern  int pascal p_col_cmd(struct _datum * *arglist);
extern  int pascal p_KeymapPush(struct _datum * *arglist);
extern  int pascal p_KeymapPop(struct _datum * *arglist);
extern  int pascal p_set_kid(struct _datum * *arglist);
extern  int pascal p_get_kid(struct _datum * *arglist);
extern  int pascal p_set_filespec(struct _datum * *arglist);
extern  int pascal p_next_filespec(struct _datum * *arglist);
extern  int pascal p_date(void);
extern  int pascal p_time(void);

extern  struct _proglist *pascal read_prog(char *fname, struct my_iobuf *f);
extern  struct _proglist *pascal define_prog(struct _program *prg);
extern  int pascal key_to_funcname(void);
extern  UCHAR *pascal keyname(int key);

/* KEYSTROKE.C */
extern  int pascal KeymapsInit(void);
extern  struct _keymap *pascal KeymapCreate(struct _keymap *src_keymap);
extern  int pascal p_kybd_defaults(struct _datum * *arglist);
extern  void pascal KeymapSetDefaults(struct _keymap *k);
extern  struct _keymap *pascal KeymapFindID(int id);
extern  int pascal KeymapGetID(void);
extern  int pascal KeymapSetCurr(int id);
extern  int pascal KeymapFindFreeSlot(void);
extern  int pascal KeymapPush(void);
extern  int pascal KeymapPop(int destroy_currmap);
extern  int pascal p_assign_key(struct _datum * *arglist);
extern  int pascal AssignKey(UCHAR *funcname,UCHAR *keys);
extern  int pascal AssignTextmacToKey(void);
extern  UCHAR *pascal GetKeyAssignment(UCHAR *keys);
extern  struct _keystroke *pascal KeymapTraverse(UCHAR *keys,int create_new);
extern  int pascal CommandDispatch(void);
extern  int pascal FunccodeDispatch(int funccode);
extern  int pascal EscapeCommand(void);
extern  int pascal find_cmd_name(UCHAR *funcname);
extern  int pascal IsKeyTypeable(int key);
extern  int pascal PromptForKeystrokes(UCHAR *keys);
extern  int pascal BadCommand(void);
extern  int pascal UserCommandToKey(void);
extern  int pascal p_UserCommandToKey(struct _datum * *arglist);
extern  int pascal CommandNameToKey(char *cmdname, BOOLEAN bCalledInMacro);
extern  int pascal _CommandNameToKey(char *cmdname, struct _keymap *keymap, BYTE *keys);

extern  int pascal SetKbdSpeed(void);
extern  int pascal getshift(void);
extern  int pascal CheckEnhancedKybd(void);

extern  int pascal KillAllBufferWindows(struct _bufinfo *b);
extern  struct _window *pascal OtherWindow(struct _window *cw);
extern  int pascal KillEmptyWindows(void);
extern  int pascal KillWindow(struct _window *w);
extern  int pascal ObscureWindow(struct _window *cw,int kill_it);
extern  int pascal UnlinkWindow(struct _window *killw);
extern  int pascal AreWindowsAdjacent(struct _window *w1,struct _window *w2);
extern  struct rect RectUnion(struct rect r1,struct rect r2);
extern  struct rect GetWindowRect(struct _window *w);
extern  int pascal SetWindowRect(struct _window *w,struct rect r);
extern  struct rect RectCreate(int row1,int col1,int row2,int col2);

extern  int pascal initlinemark(struct _bufinfo *b);
extern  int pascal markline(void);
extern  int pascal mark_until_cl(void);
extern  int pascal clear_linemarks(void);
extern  int pascal block_op(int block_cmd);

extern  int pascal play_macro(void);
extern  int pascal ReplayMacro(UCHAR *buf);
extern  int pascal define_macro(void);
extern  int pascal capture(int c);
extern  int pascal gen_macro_from_keystrokes(void);
extern  int pascal UngetMacroKey(int c);
extern  int pascal RecordCommand(int kind, char *name, int code, int nkeys);
extern  int pascal KeybdMacroExists(void);

extern  int cdecl  main(int argc,UCHAR **argv);
extern  int pascal init(void);
extern  int pascal main_loop(void);
extern  int pascal MEinterrupt(int sig);
extern  int pascal die(int aflag);
extern  int pascal re_edit(UCHAR *fname);
extern  int pascal usage(UCHAR *fname);
extern  int pascal ExitEditor(void);
extern  int pascal ReEdit(void);

extern  int pascal SearchForward(void);
extern  int pascal SearchBackward(void);
extern  int pascal search(int dir);
#ifdef VM
extern  int pascal matchaline(HANDLE line,int pos,UCHAR *pat,int dir);
#else
extern  int pascal matchaline(struct buf *line,int pos,UCHAR *pat,int dir);
#endif
extern  int pascal match_one_line(UCHAR *lin,int col,int *endcol,UCHAR *pat,int dir);
extern  int pascal amatch(UCHAR *lin,int i,UCHAR *pat,int j);
extern  int pascal omatch(UCHAR *lin,int i,UCHAR *pat,int j);
extern  int pascal patsize(UCHAR *pat);
extern  int pascal matchprint(int pos,int flag);
extern  int pascal getpat(UCHAR *pat);
extern  int pascal makpat(UCHAR *arg,UCHAR *pat,int size);
#ifdef NEWGREP
extern  UCHAR *pascal getccl(UCHAR *arg,UCHAR *pat);
#endif
extern  int pascal filset(UCHAR *lin,UCHAR *set);
extern  int pascal SubstForward(void);
extern  int pascal SubstBackward(void);
extern  int pascal substitute(int dir);
extern  int pascal do_sub(int dir,int pos,UCHAR *pat,UCHAR *sub,int approval,BOOLEAN bHasMetas);
#ifdef VM
extern  int pascal sublin(HANDLE hLine, struct buf *p,int col,UCHAR *pat,UCHAR *sub,BOOLEAN bSubstHasMetas,int approval,LINENUMBER lnum,int dir);
#else
extern  int pascal sublin(struct buf *p,int col,UCHAR *pat,UCHAR *sub,UCHAR *newtext,int maxnew,int approval,LINENUMBER lnum,int dir);
#endif
extern  int pascal maksub(UCHAR *arg,UCHAR *sub);
extern  int pascal chg_case_flag(void);

extern  int pascal option_menu(void);
extern  int pascal print_omenu(void);
extern  int pascal print_Ovalues(void);
extern  int pascal fetch_options(void);
extern  int pascal get_default_options(void);
extern  int pascal decode_options(UCHAR *line);
extern  int pascal change_option(UCHAR *param,unsigned int nval);
extern  struct _opt *pascal get_option(UCHAR *param);

extern  char *pascal strend(UCHAR *s);

extern  int pascal Cut(void);
extern  int pascal CutAndAppend(void);
extern  int pascal Copy(void);
extern  int pascal DuplLine(void);
extern  int pascal Paste(void);
extern  int pascal WritePickbuf(void);
#ifdef VM
extern  int pascal pickline(HANDLE hLine,int count,int dflag,int copyflag,int which);
#else
extern  int pascal pickline(struct buf *line,int count,int dflag,int copyflag,int which);
#endif
extern  int pascal chg_picknum(void);
extern  int pascal clear_pickbuf(int which,int dflag);
extern  int pascal put(int which,int count);
extern  int pascal MarkStream(void);
extern  int pascal MarkRect(void);
extern  int pascal Block_Cmd(int cmd,int rect);
extern  int pascal init_marker(void);
extern  int pascal put_marker(int rect);
extern  int pascal sort_marker(void);
extern  int pascal call_marked_cmd(void);
extern  int pascal Marked_dispatch(int rect);
extern  int pascal block_delete(void);
extern  int pascal rect_block_delete(int blank);
#ifdef VM
extern  int pascal range_del_char(HANDLE line,LINENUMBER cln,COLNUMBER scol,COLNUMBER ecol,int blank_it);
#else
extern  int pascal range_del_char(struct buf *line,int cln,int scol,int ecol,int blank_it);
#endif
extern  HANDLE pascal PickDelLine(HANDLE hLine, LINENUMBER cln);
extern  int pascal block_pick(int which,int dflag,int copyflag,int rect);
extern  int pascal rect_pick(int which);
#ifdef VM
extern  int pascal pickchars(int which,HANDLE line,COLNUMBER start,COLNUMBER end);
extern  int pascal rect_pickchars(int which,HANDLE line);
extern  COLNUMBER pascal text_pos(HANDLE line,COLNUMBER col);
extern  int pascal rect_expand_tabs(HANDLE line,LINENUMBER cln,int deleting);
#else
extern  int pascal pickchars(int which,struct buf *line,int start,int end);
#endif
extern  int pascal block_write(int which,int rect);
extern  int pascal highlight(int rect);
extern  int pascal rect_highlight(void);
#ifdef VM
extern  int pascal range_print(HANDLE line,int row,COLNUMBER startcol,COLNUMBER end);
#else
extern  int pascal range_print(struct buf *line,int row,COLNUMBER startcol,COLNUMBER end);
#endif
extern  int pascal block_indent(void);
#ifdef VM
extern  int pascal indent_block(HANDLE m_begin,HANDLE m_end,int mode);
#else
extern  int pascal indent_block(struct buf *m_begin,struct buf *m_end,int mode);
#endif

#ifdef VM
extern  int pascal print(HANDLE hLine,int row,struct _window *window);
#else
extern  int pascal print(struct buf *p,int row,struct _window *window);
#endif
extern  int pascal make_backup(char *fname);
extern  int same_file(char *a, char *b);
extern  void note_disk(BUFINFO *b, char *fname);
extern  int disk_changed(BUFINFO *b, char *fname);
extern  int pascal MakeBK2file(struct _bufinfo *b);
extern  int pascal drop_extension(UCHAR *fname);
extern  int pascal WriteFile(void);
#ifdef VM
extern  int pascal write_file(int got_filename,HANDLE wbuf);
extern  int pascal file_write(int outfd,HANDLE line);
#else
extern  int pascal write_file(int got_filename,struct buf *wbuf);
extern  int pascal file_write(int outfd,struct buf *line);
#endif /* VM */

extern  int pascal read_file(void);
extern  int pascal read_text(struct my_iobuf *f,struct _bufinfo *buffer);

extern  int pascal init_screen(void);
extern  int pascal WHOLE_NEW_SCREEN(void);
extern  int pascal horizontal_scroll(UCHAR dir);
#ifdef VM
extern  int pascal is_on_screen(HANDLE hLine);
#else
extern  int pascal is_on_screen(struct buf *line);
#endif
extern  int pascal refresh(void);
extern  int pascal DrawAllWindows(void);
extern  int pascal show_changes(void);
extern  int pascal DrawOneWindow(struct _window *w,int must);
extern  int pascal set_image_bad(struct _window *w,int row1,int row2);
extern  int pascal set43(void);

extern  int pascal Show_All_Status_Lines(void);
extern  int pascal Cursor_msg(void);
extern  int pascal CursorMsg_and_Restore(void);
extern  int pascal _Cursor_msg(struct _window *w);
extern  int pascal ShowMessageAndWait(char *msg);
extern  int pascal message(UCHAR *msg,int restore);
extern  int pascal err(UCHAR *msg);
extern  int pascal choice(UCHAR *msg);
extern  int pascal getarg(UCHAR *arg,UCHAR *msg,int num);
extern  int pascal accept(UCHAR *arg,int num);
extern  int pascal getintarg(UCHAR c);
extern  LINENUMBER pascal getnum(void);
extern  int pascal SetTempStatusRow(int newrow,int mode);
extern  void pascal InitCmdQueue();
extern  void near pascal QueueAddCmd(char *);
extern  int  near pascal QueueHead();
extern  int  near pascal QueuePrevElement(int);
extern  int  near pascal QueueNextElement(int);
extern  char *near pascal QueueData(int);

#ifdef VM
extern  int pascal BufPutc(HANDLE line,COLNUMBER col,int c,int cnt,int insert);
extern  int pascal BufPuts(HANDLE line,COLNUMBER col,UCHAR *str,int insert);
#else
extern  int pascal BufPutc(struct buf *line,COLNUMBER col,int c,int cnt,int insert);
extern  int pascal BufPuts(struct buf *line,COLNUMBER col,UCHAR *str,int insert);
#endif
extern  int pascal shift_right(struct buf *line,UCHAR *pos,int count);
extern  int pascal fill_with_char(struct buf *line,UCHAR *start,UCHAR *end,int c);
extern  int pascal text_extend(struct buf *line,int n);
extern  int pascal BufRealloc(struct buf *line,int needed);
extern  UCHAR *pascal RE_ALLOC(UCHAR *oldbuf,int *newmax,int width);

/* SYNTAX.C */
extern  int pascal InitSyntaxTables(void );
extern  char *pascal MoveToDelimiter(char *pos);
extern  char *pascal MovePastDelimiter(char *pos);
extern  char *pascal BackToDelimiter(char *pos,char *limit);
extern  char *pascal BackPastDelimiter(char *pos,char *limit);

/* TABS.C */
extern  int pascal init_tabs(void);
extern  int pascal fill_TAB_FILL(UCHAR *s);
extern  int pascal find_next_stop(COLNUMBER col);
extern  int pascal user_set_tabs(void);
extern  int pascal TabsNumber(void);
extern  int pascal TabsUse(int number);
extern  int pascal parse_tabstops(UCHAR *buf);

/* TELLMEM.C */
extern  int pascal print_mem(void);
extern  unsigned long pascal how_much_mem(void);

/* UNDO.C */
extern  struct undoinfo *UndoCreate(struct _bufinfo *buffer);
extern  int UndoTerminate(struct _bufinfo *buffer);
extern  struct undorec *UndoNextRecord(struct _bufinfo *buffer);
extern  int UndoGoto(struct _bufinfo *buffer,LINENUMBER linenum,COLNUMBER col);
extern  int pascal DoUndo(void );


/* UTILS.C */
#ifdef VM
extern  UCHAR *pascal abs_pos(HANDLE line,COLNUMBER col);
extern  LINENUMBER pascal cl_to_cln(HANDLE p);
extern  HANDLE pascal getnext(HANDLE line,LINENUMBER count);
#else
extern  UCHAR *pascal abs_pos(struct buf *line,COLNUMBER col);
extern  LINENUMBER pascal cl_to_cln(struct buf *p);
extern  struct buf *pascal getnext(struct buf *line,LINENUMBER count);
#endif
extern  int pascal ntopow2(int n);
#ifdef VM
extern  int pascal set_new_cl(HANDLE line,LINENUMBER num,COLNUMBER col,int rflag);
#else
extern  int pascal set_new_cl(struct buf *line,LINENUMBER num,UCHAR *pos,int rflag);
#endif
extern  UCHAR *pascal span_notalnum(UCHAR *pos);
extern  UCHAR *pascal back_alnum(UCHAR *pos,UCHAR *limit);
extern  UCHAR *pascal back_notalnum(UCHAR *pos,UCHAR *limit);
extern  UCHAR *pascal span_alnum(UCHAR *pos);
extern  UCHAR *pascal span_blanks(UCHAR *pos);
extern  UCHAR *pascal back_blanks(UCHAR *pos,UCHAR *limit);
extern  UCHAR *pascal back_chars(UCHAR *pos,UCHAR *limit);
extern  UCHAR *pascal span_chars(UCHAR *pos);
#ifdef VM
extern  int pascal is_all_blanks(HANDLE p);
#else
extern  int pascal is_all_blanks(struct buf *p);
#endif
extern  int pascal esc(UCHAR c);
extern  UCHAR *pascal emalloc(unsigned int size);
extern  UCHAR *pascal strsave(UCHAR *str);
extern  int pascal BACK(void);
extern  UCHAR *pascal cmax(UCHAR *s1,UCHAR *s2);
extern  int pascal max(int a,int b);
extern  int pascal min(int a,int b);
extern  LINENUMBER pascal lmin(LINENUMBER a, LINENUMBER b);
extern  int pascal fgetline(struct my_iobuf *fp,UCHAR *s,int n,BOOLEAN *bHasTabs);
extern  struct my_iobuf *pascal sysfile_open(UCHAR *fname,int mode);
extern  UCHAR *pascal env_parse(UCHAR *src,UCHAR *dest);
extern  int pascal do_unix_cmd(void);
extern  int pascal gen_int_return(int n);
extern  int pascal gen_str_return(UCHAR *s);

/* VIDEO.C */
extern  int cdecl  scrnclr(void);
extern  int pascal cursize(void);
extern  int pascal getDisp(void);
extern  int cdecl  scrnpos(int row,int col);
extern  int pascal scrnwhr(int *row,int *col);
extern  int pascal clrline(int attr,int maxcol);
extern  int pascal tty_outc(int c,int attr);
extern  int pascal ShowDOSScreen(void);

/* WINDOW.C */
extern  struct _window *pascal init_window(void);
extern  struct _window *pascal WindowCreate(int row1,int col1,int row2,int col2);
extern  int pascal AttachBufferToNewWindow(struct _bufinfo *b);
extern  int pascal AttachBufferToWindow(struct _window *w,struct _bufinfo *b);
extern  struct _window *pascal find_window(int id);
extern  int pascal NewWindowSize(struct _window *w1,struct _window *w,int mode);
extern  int pascal WindowChangeColor(void);
extern  int pascal _wincolor(struct _window *w,int color);
extern  int pascal xplode_currwin(void);
extern  int pascal explode_win(struct _window *window);
extern  int pascal unxplode_win(void);
extern  int pascal SetWindowVisibility(int visibility);
extern  int pascal UserMoveEdge(void);
extern  int pascal WinMoveEdge(int which,int edge);
extern  int pascal WinDebug(void);

/* WORDWRAP.C */
extern  int pascal do_wordwrap(void);
extern  int pascal set_rmargin(void);
extern  int pascal toggle_wordwrap(void);

/* WORLD.C */
extern  int pascal save_world(int mode);
extern  int pascal make_new_world(void);
extern  int pascal UserSplitVertically(void);
extern  int pascal split_world(void);
extern  int pascal exit_split(void);
extern  int pascal sync_window(void);
extern  int pascal need_line(BUFINFO *b);
extern  int pascal GotoNextWindow(void);
extern  int pascal GotoPrevWindow(void);
extern  int pascal go_window(int mode);
extern  int pascal new_currfile(UCHAR *fname);
extern  int pascal check_split(void);
extern  int pascal sync_both(void);

/* VM.C */
extern  int pascal DisplayPagelistInfo(void);
extern  int pascal SwapTest(void);


/* LINEIDX.C */
extern int pascal jap_ntabstop(COLNUMBER col);
extern int pascal infreespace(HANDLE line, COLNUMBER col);
extern pascal freespace_curson(void);
extern pascal freespace_cursoff(void);
extern COLNUMBER pascal linecol(HANDLE line, COLNUMBER idx);
extern COLNUMBER pascal lineidx(HANDLE line, COLNUMBER col);
extern pascal entab_line(HANDLE line);
extern pascal detab_line(HANDLE line);


