bool submit_game(const char *text)
{
    if (!patches::verify(patches::signatures::Cbuf_AddText))
        return false;
    using Cbuf = void(__fastcall *)(int, const char *);
    __try
    {
        patches::as<Cbuf>(patches::Cbuf_AddText)(0, text);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
