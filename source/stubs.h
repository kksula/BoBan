struct BR:ITfRange{
 STDMETHODIMP GetText( TfEditCookie , DWORD , WCHAR *, ULONG , ULONG *) override{return E_NOTIMPL;}
 STDMETHODIMP SetText( TfEditCookie , DWORD , const WCHAR *, LONG ) override{return E_NOTIMPL;}
 STDMETHODIMP GetFormattedText( TfEditCookie , IDataObject **) override{return E_NOTIMPL;}
 STDMETHODIMP GetEmbedded( TfEditCookie , REFGUID , REFIID , IUnknown **) override{return E_NOTIMPL;}
 STDMETHODIMP InsertEmbedded( TfEditCookie , DWORD , IDataObject *) override{return E_NOTIMPL;}
 STDMETHODIMP ShiftStart( TfEditCookie , LONG , LONG *, const TF_HALTCOND *) override{return E_NOTIMPL;}
 STDMETHODIMP ShiftEnd( TfEditCookie , LONG , LONG *, const TF_HALTCOND *) override{return E_NOTIMPL;}
 STDMETHODIMP ShiftStartToRange( TfEditCookie , ITfRange *, TfAnchor ) override{return E_NOTIMPL;}
 STDMETHODIMP ShiftEndToRange( TfEditCookie , ITfRange *, TfAnchor ) override{return E_NOTIMPL;}
 STDMETHODIMP ShiftStartRegion( TfEditCookie , TfShiftDir , WINBOOL *) override{return E_NOTIMPL;}
 STDMETHODIMP ShiftEndRegion( TfEditCookie , TfShiftDir , WINBOOL *) override{return E_NOTIMPL;}
 STDMETHODIMP IsEmpty( TfEditCookie , WINBOOL *) override{return E_NOTIMPL;}
 STDMETHODIMP Collapse( TfEditCookie , TfAnchor ) override{return E_NOTIMPL;}
 STDMETHODIMP IsEqualStart( TfEditCookie , ITfRange *, TfAnchor , WINBOOL *) override{return E_NOTIMPL;}
 STDMETHODIMP IsEqualEnd( TfEditCookie , ITfRange *, TfAnchor , WINBOOL *) override{return E_NOTIMPL;}
 STDMETHODIMP CompareStart( TfEditCookie , ITfRange *, TfAnchor , LONG *) override{return E_NOTIMPL;}
 STDMETHODIMP CompareEnd( TfEditCookie , ITfRange *, TfAnchor , LONG *) override{return E_NOTIMPL;}
 STDMETHODIMP AdjustForInsert( TfEditCookie , ULONG , WINBOOL *) override{return E_NOTIMPL;}
 STDMETHODIMP GetGravity( TfGravity *, TfGravity *) override{return E_NOTIMPL;}
 STDMETHODIMP SetGravity( TfEditCookie , TfGravity , TfGravity ) override{return E_NOTIMPL;}
 STDMETHODIMP Clone( ITfRange **) override{return E_NOTIMPL;}
 STDMETHODIMP GetContext( ITfContext **) override{return E_NOTIMPL;}
};
struct BP:ITfProperty{
 STDMETHODIMP GetType( GUID *) override{return E_NOTIMPL;}
 STDMETHODIMP EnumRanges( TfEditCookie , IEnumTfRanges **, ITfRange *) override{return E_NOTIMPL;}
 STDMETHODIMP GetValue( TfEditCookie , ITfRange *, VARIANT *) override{return E_NOTIMPL;}
 STDMETHODIMP GetContext( ITfContext **) override{return E_NOTIMPL;}
 STDMETHODIMP FindRange( TfEditCookie , ITfRange *, ITfRange **, TfAnchor ) override{return E_NOTIMPL;}
 STDMETHODIMP SetValueStore( TfEditCookie , ITfRange *, ITfPropertyStore *) override{return E_NOTIMPL;}
 STDMETHODIMP SetValue( TfEditCookie , ITfRange *, const VARIANT *) override{return E_NOTIMPL;}
 STDMETHODIMP Clear( TfEditCookie , ITfRange *) override{return E_NOTIMPL;}
};
struct BC:ITfContext{
 STDMETHODIMP RequestEditSession( TfClientId , ITfEditSession *, DWORD , HRESULT *) override{return E_NOTIMPL;}
 STDMETHODIMP InWriteSession( TfClientId , WINBOOL *) override{return E_NOTIMPL;}
 STDMETHODIMP GetSelection( TfEditCookie , ULONG , ULONG , TF_SELECTION *, ULONG *) override{return E_NOTIMPL;}
 STDMETHODIMP SetSelection( TfEditCookie , ULONG , const TF_SELECTION *) override{return E_NOTIMPL;}
 STDMETHODIMP GetStart( TfEditCookie , ITfRange **) override{return E_NOTIMPL;}
 STDMETHODIMP GetEnd( TfEditCookie , ITfRange **) override{return E_NOTIMPL;}
 STDMETHODIMP GetActiveView( ITfContextView **) override{return E_NOTIMPL;}
 STDMETHODIMP EnumViews( IEnumTfContextViews **) override{return E_NOTIMPL;}
 STDMETHODIMP GetStatus( TF_STATUS *) override{return E_NOTIMPL;}
 STDMETHODIMP GetProperty( REFGUID , ITfProperty **) override{return E_NOTIMPL;}
 STDMETHODIMP GetAppProperty( REFGUID , ITfReadOnlyProperty **) override{return E_NOTIMPL;}
 STDMETHODIMP TrackProperties( const GUID **, ULONG , const GUID **, ULONG , ITfReadOnlyProperty **) override{return E_NOTIMPL;}
 STDMETHODIMP EnumProperties( IEnumTfProperties **) override{return E_NOTIMPL;}
 STDMETHODIMP GetDocumentMgr( ITfDocumentMgr **) override{return E_NOTIMPL;}
 STDMETHODIMP CreateRangeBackup( TfEditCookie , ITfRange *, ITfRangeBackup **) override{return E_NOTIMPL;}
};
struct BCC:ITfContextComposition{
 STDMETHODIMP StartComposition( TfEditCookie , ITfRange *, ITfCompositionSink *, ITfComposition **) override{return E_NOTIMPL;}
 STDMETHODIMP EnumCompositions( IEnumITfCompositionView **) override{return E_NOTIMPL;}
 STDMETHODIMP FindComposition( TfEditCookie , ITfRange *, IEnumITfCompositionView **) override{return E_NOTIMPL;}
 STDMETHODIMP TakeOwnership( TfEditCookie , ITfCompositionView *, ITfCompositionSink *, ITfComposition **) override{return E_NOTIMPL;}
};
struct BV:ITfContextView{
 STDMETHODIMP GetRangeFromPoint( TfEditCookie , const POINT *, DWORD , ITfRange **) override{return E_NOTIMPL;}
 STDMETHODIMP GetTextExt( TfEditCookie , ITfRange *, RECT *, WINBOOL *) override{return E_NOTIMPL;}
 STDMETHODIMP GetScreenExt( RECT *) override{return E_NOTIMPL;}
 STDMETHODIMP GetWnd( HWND *) override{return E_NOTIMPL;}
};
struct BI:ITfInsertAtSelection{
 STDMETHODIMP InsertTextAtSelection( TfEditCookie , DWORD , const WCHAR *, LONG , ITfRange **) override{return E_NOTIMPL;}
 STDMETHODIMP InsertEmbeddedAtSelection( TfEditCookie , DWORD , IDataObject *, ITfRange **) override{return E_NOTIMPL;}
};
struct BS:ITfSource{
 STDMETHODIMP AdviseSink( REFIID , IUnknown *, DWORD *) override{return E_NOTIMPL;}
 STDMETHODIMP UnadviseSink( DWORD ) override{return E_NOTIMPL;}
};
struct BK:ITfComposition{
 STDMETHODIMP GetRange( ITfRange **) override{return E_NOTIMPL;}
 STDMETHODIMP ShiftStart( TfEditCookie , ITfRange *) override{return E_NOTIMPL;}
 STDMETHODIMP ShiftEnd( TfEditCookie , ITfRange *) override{return E_NOTIMPL;}
 STDMETHODIMP EndComposition( TfEditCookie ) override{return E_NOTIMPL;}
};
