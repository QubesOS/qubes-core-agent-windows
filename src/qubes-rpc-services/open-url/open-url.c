/*
 * The Qubes OS Project, http://www.qubes-os.org
 *
 * Copyright (c) Invisible Things Lab
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 *
 */

#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <log.h>

// Same policy as qubes.OpenURL in qubes-core-agent-linux: only web URLs are opened.
static BOOL IsAllowedUrl(IN const char *url)
{
    const char *allowedPrefixes[] = { "http://", "https://", "ftp://" };
    BOOL allowed = FALSE;

    for (size_t i = 0; i < ARRAYSIZE(allowedPrefixes); i++)
    {
        if (_strnicmp(url, allowedPrefixes[i], strlen(allowedPrefixes[i])) == 0)
            allowed = TRUE;
    }

    // ShellExecute puts the URL into the handler's command line. Accept only printable
    // ASCII without spaces, quotes and backslashes (URLs encode anything else as %XX),
    // so that the URL cannot split or end the handler's argument.
    for (const char *c = url; allowed && *c; c++)
    {
        if (*c == '"' || *c == '\\' || (unsigned char)*c <= 0x20 || (unsigned char)*c >= 0x7f)
            allowed = FALSE;
    }

    return allowed;
}

// Read the first line up to maxLen bytes. Stop at '\n' without waiting for EOF,
// and refuse lines longer than maxLen instead of opening a truncated URL.
static BOOL ReadUrlLine(IN HANDLE input, OUT char *buf, IN DWORD maxLen)
{
    DWORD total = 0;

    while (total <= maxLen)
    {
        char ch;
        DWORD got = 0;

        if (!ReadFile(input, &ch, 1, &got, NULL))
        {
            if (GetLastError() == ERROR_BROKEN_PIPE)
                break;
            return FALSE;
        }
        if (got == 0 || ch == '\n')
            break;
        if (ch == '\0' || total == maxLen)
            return FALSE;
        buf[total++] = ch;
    }

    if (total > 0 && buf[total - 1] == '\r')
        total--;
    buf[total] = '\0';
    return total > 0;
}

int APIENTRY wWinMain(_In_ HINSTANCE instance, _In_opt_ HINSTANCE previousInstance, _In_ WCHAR *commandLine, _In_ int showState)
{
    UNREFERENCED_PARAMETER(instance);
    UNREFERENCED_PARAMETER(previousInstance);
    UNREFERENCED_PARAMETER(commandLine);
    UNREFERENCED_PARAMETER(showState);

    char *Url;
    const DWORD BufferSize = 4096;

    Url = malloc(BufferSize + 1);
    if (Url == NULL)
        return ERROR_NOT_ENOUGH_MEMORY;

    if (!ReadUrlLine(GetStdHandle(STD_INPUT_HANDLE), Url, BufferSize))
    {
        LogError("empty or oversized URL request");
        free(Url);
        return ERROR_INVALID_PARAMETER;
    }

    LogDebug("request: %S", Url);

    if (!IsAllowedUrl(Url))
    {
        LogError("refusing to open: not an http(s) or ftp URL");
        free(Url);
        return ERROR_INVALID_PARAMETER;
    }

    if ((INT_PTR)ShellExecuteA(NULL, "open", Url, NULL, NULL, SW_SHOWNORMAL) <= 32)
    {
        DWORD err = win_perror("ShellExecute failed");
        free(Url);
        return err ? err : ERROR_GEN_FAILURE;
    }

    free(Url);
    return ERROR_SUCCESS;
}
