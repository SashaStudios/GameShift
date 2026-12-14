#pragma once
#include "frames.hpp"
#include "../core/windows.hpp"
#include <bcrypt.h>
namespace lab {
inline vector<fs::path> chooseCsv(HWND owner,int group){
    vector<wchar_t> buf(65536);
    OPENFILENAMEW d{sizeof(d)};d.hwndOwner=owner;
    d.lpstrTitle=group?L"После • выберите записи PresentMon":L"До • выберите записи PresentMon";
    d.lpstrFilter=L"Записи PresentMon\0*.csv\0";
    d.lpstrFile=buf.data();d.nMaxFile=DWORD(buf.size()-1);
    d.Flags=OFN_EXPLORER|OFN_ALLOWMULTISELECT|OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
    if(!GetOpenFileNameW(&d)){
        if(CommDlgExtendedError())MessageBoxW(owner,L"Не удалось получить список файлов. Попробуйте выбрать меньше записей.",L"GameShift",MB_ICONINFORMATION);
        return {};
    }
    fs::path first=buf.data();
    const wchar_t* p=buf.data()+wcslen(buf.data())+1;
    if(!*p)return {first};
    vector<fs::path> files;
    for(;*p;p+=wcslen(p)+1)files.push_back(first/p);
    return files;
}
// Read sequentially. The caller publishes the copy only after the whole batch succeeds.
inline S importCsv(const vector<fs::path>& files,int group,Series& copy){
    if(files.empty()||group<0||group>1)return L"Нет файлов для импорта.";
    if(files.size()>32)return L"Выберите до 32 файлов за один раз.";
    BCRYPT_ALG_HANDLE algorithm{};
    if(BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)
        return L"Не удалось начать проверку повторов.";
    struct Close {BCRYPT_ALG_HANDLE h; ~Close(){BCryptCloseAlgorithmProvider(h,0);}} guard{algorithm};
    size_t index=0;
    for(const auto& path:files){
        S prefix=L"Файл "+to_wstring(++index)+L" («"+path.filename().wstring()+L"»). ";
        auto data=readFile(path,32*1024*1024);
        if(!data)return prefix+L"Не удалось прочитать CSV до 32 МиБ.";
        string digest(32,'\0');
        if(BCryptHash(algorithm,nullptr,0,reinterpret_cast<PUCHAR>(data->data()),ULONG(data->size()),
                 reinterpret_cast<PUCHAR>(digest.data()),ULONG(digest.size()))<0)
            return prefix+L"Не удалось проверить повтор.";
        if(copy.sources.count(digest))return prefix+L"Эта запись уже добавлена или выбрана дважды.";
        istringstream input(move(*data));
        if(!copy.add(input,group,digest))return prefix+L"Проверьте игру, процесс, цепочку и наличие 1000 интервалов MsBetweenPresents.";
    }
    return {};
}
}
