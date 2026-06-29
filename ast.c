void get_token(void);
int peek(char *s);

int load_int(char *p)
{
    return (p[0] & 255) +
           ((p[1] & 255) << 8) +
           ((p[2] & 255) << 16) +
           ((p[3] & 255) << 24);
}

void save_int(char *p, int n)
{
    p[0] = n;
    p[1] = n >> 8;
    p[2] = n >> 16;
    p[3] = n >> 24;
}

int accept(char *s)
{
    if (peek(s)) {
        get_token();
        return 1;
    }
    return 0;
}
