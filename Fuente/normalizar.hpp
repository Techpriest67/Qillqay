#pragma once
namespace spacing {
struct Preview {
    const wstring raw;
    Plan plan;
    explicit Preview(View text):raw(text),plan(raw){}
    wstring cell(int row,int column)const{
        if(row<0 || row>=int(plan.edits.size()))return {};
        const auto& e=plan.edits[row];
        switch(column){
        case 0:return to_wstring(e.line);
        case 1:return to_wstring(e.to-e.from-1);
        case 2:return to_wstring(e.count-1);
        default:
            if(e.tail)return tx(L"Fin del documento",L"End of document",L"Qillqapa tukukuynin");
            return raw.substr(e.to,min(160,lineEnd(raw,e.to)-e.to));
        }
    }
};
#ifdef QILLQAY_VALIDAR
inline void (*checkDialog)(HWND)=nullptr;
#endif
INT_PTR CALLBACK previewProc(HWND dlg,UINT msg,WPARAM wp,LPARAM lp){
    auto* data=reinterpret_cast<Preview*>(GetWindowLongPtrW(dlg,DWLP_USER));
    switch(msg){
    case WM_INITDIALOG:{
        data=reinterpret_cast<Preview*>(lp);SetWindowLongPtrW(dlg,DWLP_USER,lp);
        themes::frame(dlg,cfg.dark(),pal);
        SetWindowTextW(dlg,tx(L"Normalizar espaciado",L"Normalize spacing",L"Ch’usaq sinrikunata allichay"));
        SetDlgItemTextW(dlg,100,tx(L"Revisa las líneas en blanco antes de cada fragmento.",
            L"Review the blank lines before each passage.",L"Sapa t’aqap ñawpaqninpi ch’usaq sinrikunata qhaway."));
        SetDlgItemTextW(dlg,IDOK,tx(L"Aplicar",L"Apply",L"Churay"));
        SetDlgItemTextW(dlg,IDCANCEL,tx(L"Cancelar",L"Cancel",L"Saqiy"));
        auto count=to_wstring(data->plan.edits.size())+tx(L" cambios",L" changes",L" tikraykuna");
        if(data->plan.edits.size()==1)count=tx(L"1 cambio",L"1 change",L"1 tikray");
        SetDlgItemTextW(dlg,102,count.c_str());
        HWND list=GetDlgItem(dlg,101);
        themes::control(list,cfg.dark());themes::control(ListView_GetHeader(list),cfg.dark());
        themes::control(GetDlgItem(dlg,IDOK),cfg.dark());themes::control(GetDlgItem(dlg,IDCANCEL),cfg.dark());
        ListView_SetExtendedListViewStyle(list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
        ListView_SetBkColor(list,pal.chrome);ListView_SetTextBkColor(list,pal.chrome);
        ListView_SetTextColor(list,pal.fg);
        const wchar_t* names[]={tx(L"Línea",L"Line",L"Sinri"),tx(L"Antes",L"Before",L"Ñawpaq"),
            tx(L"Después",L"After",L"Qhipa"),tx(L"Texto",L"Text",L"Qillqa")};
        RECT bounds{};GetClientRect(list,&bounds);
        int unit=bounds.right/7;
        for(int i=0;i<4;++i){
            LVCOLUMNW c{};c.mask=LVCF_WIDTH|LVCF_TEXT|LVCF_FMT;
            c.fmt=i==1 || i==2?LVCFMT_CENTER:LVCFMT_LEFT;
            c.cx=i<3?unit:bounds.right-unit*3-winScale::metric(SM_CXVSCROLL,dpi)-2;
            c.pszText=const_cast<wchar_t*>(names[i]);ListView_InsertColumn(list,i,&c);
        }
        ListView_SetItemCount(list,int(data->plan.edits.size()));
#ifdef QILLQAY_VALIDAR
        if(checkDialog)checkDialog(dlg);
#endif
        return TRUE;
    }
    case WM_NOTIFY:{
        auto* info=reinterpret_cast<NMLVDISPINFOW*>(lp);
        if(data && info->hdr.idFrom==101 && info->hdr.code==LVN_GETDISPINFOW &&
           (info->item.mask&LVIF_TEXT)){
            auto& item=info->item;
            auto text=data->cell(item.iItem,item.iSubItem);
            if(item.pszText && item.cchTextMax>0)lstrcpynW(item.pszText,text.c_str(),item.cchTextMax);
            return TRUE;
        }
        break;
    }
    case WM_CTLCOLORDLG:case WM_CTLCOLORSTATIC:{
        HDC dc=HDC(wp);SetBkColor(dc,pal.bg);SetTextColor(dc,pal.fg);SetDCBrushColor(dc,pal.bg);
        return INT_PTR(GetStockObject(DC_BRUSH));
    }
    case WM_COMMAND:
        if(LOWORD(wp)==IDOK || LOWORD(wp)==IDCANCEL){EndDialog(dlg,LOWORD(wp));return TRUE;}
        break;
    case WM_CLOSE:EndDialog(dlg,IDCANCEL);return TRUE;
    }
    return FALSE;
}
bool available(){
    return doc().mode==Visual && !doc().guide && !scriptMark(doc().raw).present;
}
void normalize(){
    if(!available() || composing || busy)return;
    remember();auto* target=&doc();
    Preview preview(target->raw);auto& plan=preview.plan;
    if(plan.edits.empty()){
        statusText=tx(L"Espaciado uniforme",L"Spacing is already consistent",L"Ch’usaq sinrikuna allinmi");
        invalidateFooter();return;
    }
    if(length(preview.raw)+plan.delta>int(visualLimit)){
        alert(tx(L"El resultado supera el límite de Visual.",L"The result exceeds the Visual mode limit.",
                 L"Rikuy nisqapa tupunta yallin."));return;
    }
    if(DialogBoxParamW(instance,MAKEINTRESOURCEW(206),win,previewProc,LPARAM(&preview))!=IDOK)return;
    if(active<0 || &doc()!=target || !available() || target->raw!=preview.raw)return;
    auto mapped=[&](Range r){return Range{plan.map(r.a),plan.map(r.b)};};
    bool same=sidePane.open() && sidePane.index==active;
    if(same && !sidePane.stale)rememberOther();
    auto other=same?mapped(sidePane.sel):Range{};
    pending=0;
    applyChange(plan.patch(preview.raw),mapped(target->sel),false,false);
    if(same)sidePane.sel=other;
    render(true,true);
}
}
