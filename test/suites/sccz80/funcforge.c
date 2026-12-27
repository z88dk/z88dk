/* A file-scope object with the derived __func__ name is not that array. */
static const char st_probe___func__[] = "FAKE!";

int probe(void)
{
    return __func__[0];
}
