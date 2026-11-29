import 'dart:convert';
import 'dart:io';
import 'dart:math';
import 'package:material_ui/material_ui.dart';
import 'package:flutter/services.dart';

class ApiConsoleScreen extends StatefulWidget {
  const ApiConsoleScreen({super.key});
  @override
  State<ApiConsoleScreen> createState() => _ApiConsoleScreenState();
}
class _Field {
  const _Field(this.name,this.label,{this.initial='',this.multiline=false,this.file=false});
  final String name,label,initial;
  final bool multiline,file;
}
class _Op {
  const _Op(this.title,this.method,this.path,{this.fields=const [],this.mtls=false,this.multipart=false,this.note='' });
  final String title,method,path,note;
  final List<_Field> fields;
  final bool mtls,multipart;
}
final _ops=<_Op>[
  _Op('Health','GET','/api/v1/health'),
  _Op('Enrollment complete','POST','/api/v1/enrollment/complete',fields:[_Field('invitationToken','Invitation token'),_Field('csrPem','CSR PEM',multiline:true)],note:'РђРЅРѕРЅРёРјРЅС‹Р№ endpoint. CSR СЃРѕРґРµСЂР¶РёС‚ РїСѓР±Р»РёС‡РЅС‹Р№ РєР»СЋС‡.'),
  _Op('Create invitation','POST','/api/v1/admin/clients/{clientId}/enrollment-invitations',mtls:true,fields:[_Field('clientId','Client ID'),_Field('lifetimeMinutes','Lifetime minutes',initial:'15')]),
  _Op('List clients','GET','/api/v1/admin/clients',mtls:true),
  _Op('Create client','POST','/api/v1/admin/clients',mtls:true,fields:[_Field('displayName','Display name'),_Field('roles','Roles JSON array',initial:'["SigningOperator"]',multiline:true)]),
  _Op('Client status','PUT','/api/v1/admin/clients/{clientId}/status',mtls:true,fields:[_Field('clientId','Client ID'),_Field('status','Status',initial:'Active')]),
  _Op('Client roles','PUT','/api/v1/admin/clients/{clientId}/roles',mtls:true,fields:[_Field('clientId','Client ID'),_Field('roles','Roles JSON array',initial:'["SigningOperator"]',multiline:true)]),
  _Op('Client certificates','GET','/api/v1/admin/clients/{clientId}/certificates',mtls:true,fields:[_Field('clientId','Client ID')]),
  _Op('Registry audit','GET','/api/v1/admin/registry/audit',mtls:true,fields:[_Field('limit','Limit',initial:'100')]),
  _Op('Admin status','GET','/api/v1/admin/status',mtls:true),
  _Op('CryptoPro certificates','GET','/api/v1/admin/certificates',mtls:true),
  _Op('Get logging','GET','/api/v1/admin/logging',mtls:true),
  _Op('Update logging','PUT','/api/v1/admin/logging',mtls:true,fields:[_Field('interactionLoggingEnabled','Interaction logging enabled',initial:'true')]),
  _Op('Read logs','GET','/api/v1/admin/logs/{category}/{date}',mtls:true,fields:[_Field('category','Category',initial:'service'),_Field('date','Date yyyy-MM-dd',initial:DateTime.now().toIso8601String().substring(0,10))]),
  _Op('Sign detached','POST','/api/v1/signatures/detached',mtls:true,multipart:true,fields:[_Field('document','Document file path',file:true),_Field('thumbprint','Certificate thumbprint'),_Field('profile','Profile',initial:'CAdES-BES'),_Field('tspUrl','TSP URL (optional)')],note:'multipart/form-data. РЈСЃРїРµС€РЅС‹Р№ РѕС‚РІРµС‚: Р±РёРЅР°СЂРЅС‹Р№ .p7s.'),
  _Op('Sign attached','POST','/api/v1/signatures/attached',mtls:true,multipart:true,fields:[_Field('document','Document file path',file:true),_Field('thumbprint','Certificate thumbprint'),_Field('profile','Profile',initial:'CAdES-BES'),_Field('tspUrl','TSP URL (optional)')],note:'multipart/form-data. РЈСЃРїРµС€РЅС‹Р№ РѕС‚РІРµС‚: Р±РёРЅР°СЂРЅС‹Р№ .p7m.'),
  _Op('Verify detached','POST','/api/v1/signatures/verify/detached',mtls:true,multipart:true,fields:[_Field('document','Original document path',file:true),_Field('signature','Signature .p7s path',file:true),_Field('profile','Profile',initial:'CAdES-BES')],note:'JSON response: valid, apiSucceeded, status, signerSubject, signingTime.'),
  _Op('Verify attached','POST','/api/v1/signatures/verify/attached',mtls:true,multipart:true,fields:[_Field('signature','Signed .p7m path',file:true),_Field('profile','Profile',initial:'CAdES-BES')],note:'JSON response: valid, apiSucceeded, status, signerSubject, signingTime.'),
];

class _ApiConsoleScreenState extends State<ApiConsoleScreen> with SingleTickerProviderStateMixin {
  final _server=TextEditingController(text:'https://localhost:8443');
  final _http=HttpClient()..connectionTimeout=const Duration(seconds:12);
  final _fields=<String,TextEditingController>{};
  final _results=<int,String>{};
  final _busy=<int>{};
  late final TabController _tabs;
  @override
  void initState(){
    super.initState();
    _tabs=TabController(length:_ops.length,vsync:this);
    for(var i=0;i<_ops.length;i++){for(final f in _ops[i].fields){_fields['$i:${f.name}']=TextEditingController(text:f.initial);}}
  }
  TextEditingController _field(int i,String name)=>_fields['$i:$name']!;
  @override
  void dispose(){_tabs.dispose();_server.dispose();_http.close(force:true);for(final c in _fields.values){c.dispose();}super.dispose();}

  Uri _uri(String path){
    final b=Uri.tryParse(_server.text.trim());
    if(b==null||b.scheme!='https'||!b.hasAuthority||b.host.isEmpty||b.userInfo.isNotEmpty||b.query.isNotEmpty||b.fragment.isNotEmpty){throw const FormatException('Р’РІРµРґРёС‚Рµ РєРѕСЂСЂРµРєС‚РЅС‹Р№ HTTPS URL Signing Service.');}
    return b.replace(path:b.path.replaceFirst(RegExp(r'/+$'),'')+path);
  }
  String _path(int i){
    var p=_ops[i].path;
    for(final f in _ops[i].fields){if(p.contains('{${f.name}}')){final v=_field(i,f.name).text.trim();if(v.isEmpty)throw FormatException('Р—Р°РїРѕР»РЅРёС‚Рµ ${f.label}.');p=p.replaceAll('{${f.name}}',Uri.encodeComponent(v));}}
    if(_ops[i].title=='Registry audit'&&_field(i,'limit').text.trim().isNotEmpty){p+='?limit=${Uri.encodeQueryComponent(_field(i,'limit').text.trim())}';}
    return p;
  }
  Map<String,dynamic> _body(int i,_Op op){
    final out=<String,dynamic>{};
    for(final f in op.fields){
      final v=_field(i,f.name).text.trim();
      if(v.isEmpty||['clientId','limit','category','date'].contains(f.name))continue;
      if(f.name=='lifetimeMinutes'){out[f.name]=int.tryParse(v)??15;}
      else if(f.name=='roles'){final x=jsonDecode(v);if(x is! List)throw const FormatException('Roles РґРѕР»Р¶РЅС‹ Р±С‹С‚СЊ JSON-РјР°СЃСЃРёРІРѕРј.');out[f.name]=x;}
      else if(f.name=='interactionLoggingEnabled'){if(v!='true'&&v!='false')throw const FormatException('Р”РѕРїСѓСЃС‚РёРјС‹ true РёР»Рё false.');out[f.name]=v=='true';}
      else{out[f.name]=v;}
    }
    return out;
  }
  Future<void> _multipart(HttpClientRequest req,int i,_Op op) async{
    final boundary='medialog-${Random.secure().nextInt(1<<32)}-${DateTime.now().microsecondsSinceEpoch}';
    req.headers.set(HttpHeaders.contentTypeHeader,'multipart/form-data; boundary=$boundary');
    for(final f in op.fields){
      final v=_field(i,f.name).text.trim();
      if(v.isEmpty&&f.name=='tspUrl')continue;
      if(v.isEmpty)throw FormatException('Р—Р°РїРѕР»РЅРёС‚Рµ ${f.label}.');
      if(f.file){
        final file=File(v);if(!await file.exists())throw FormatException('Р¤Р°Р№Р» РЅРµ РЅР°Р№РґРµРЅ: $v');
        final name=v.split(RegExp(r'[\\/]')).last.replaceAll('"','');
        req.write('--$boundary\r\nContent-Disposition: form-data; name="${f.name}"; filename="$name"\r\nContent-Type: application/octet-stream\r\n\r\n');
        req.add(await file.readAsBytes());req.write('\r\n');
      }else{req.write('--$boundary\r\nContent-Disposition: form-data; name="${f.name}"\r\n\r\n$v\r\n');}
    }
    req.write('--$boundary--\r\n');
  }
  String _response(List<int> bytes,String mime){
    if(bytes.isEmpty)return '(empty body)';
    if(mime.contains('json')||mime.startsWith('text/')){final s=utf8.decode(bytes,allowMalformed:true);try{return const JsonEncoder.withIndent('  ').convert(jsonDecode(s));}catch(_){return s;}}
    return 'Р‘РёРЅР°СЂРЅС‹Р№ РѕС‚РІРµС‚: ${bytes.length} Р±Р°Р№С‚, MIME $mime. РЎРѕС…СЂР°РЅРµРЅРёРµ С„Р°Р№Р»Р° Р±СѓРґРµС‚ РїРѕРґРєР»СЋС‡РµРЅРѕ РІ СЃР»РµРґСѓСЋС‰РµРј СЌС‚Р°РїРµ.';
  }
  Future<void> _run(int i) async{
    final op=_ops[i];if(_busy.contains(i))return;
    setState(()=>_busy.add(i));
    try{
      final path=_path(i);final uri=_uri(path);
      if(op.mtls){setState(()=>_results[i]='Р—РђРџР РћРЎ РќР• РћРўРџР РђР’Р›Р•Рќ\n\nEndpoint С‚СЂРµР±СѓРµС‚ mTLS Рё Р·Р°СЂРµРіРёСЃС‚СЂРёСЂРѕРІР°РЅРЅС‹Р№ РєР»РёРµРЅС‚СЃРєРёР№ СЃРµСЂС‚РёС„РёРєР°С‚. РўРµРєСѓС‰РёР№ Flutter transport РЅРµ СѓРјРµРµС‚ РёСЃРїРѕР»СЊР·РѕРІР°С‚СЊ non-exportable private key РёР· Windows CNG.\n\nРќСѓР¶РµРЅ Windows native mTLS adapter СЃ РґРѕСЃС‚СѓРїРѕРј Рє CNG key handle. РќРµР»СЊР·СЏ РѕР±С…РѕРґРёС‚СЊ СЌС‚Рѕ СЌРєСЃРїРѕСЂС‚РѕРј Р·Р°РєСЂС‹С‚РѕРіРѕ РєР»СЋС‡Р° РёР»Рё РѕС‚РєР»СЋС‡РµРЅРёРµРј TLS validation.');return;}
      final req=await _http.openUrl(op.method,uri).timeout(const Duration(seconds:12));
      req.headers.set(HttpHeaders.acceptHeader,'*/*');
      if(op.multipart){await _multipart(req,i,op);}else if(op.method!='GET'){req.headers.contentType=ContentType.json;req.write(jsonEncode(_body(i,op)));}
      final res=await req.close().timeout(const Duration(seconds:35));
      final bytes=await res.fold<List<int>>(<int>[],(a,b)=>a..addAll(b));
      final mime=res.headers.contentType?.mimeType??'unknown';
      final headerLines = <String>[];
      res.headers.forEach((name, values) {
        headerLines.add('$name: ${values.join(', ')}');
      });
      final headers = headerLines.join('\n');
      setState(()=>_results[i]='HTTP ${res.statusCode} ${res.reasonPhrase}\n$uri\nContent-Type: $mime\n\nHEADERS\n$headers\n\nBODY\n${_response(bytes,mime)}');
    }on SocketException catch(e){setState(()=>_results[i]='NETWORK ERROR\n${e.message}');}
    on HandshakeException catch(e){setState(()=>_results[i]='TLS ERROR\n${e.message}\nРџСЂРѕРІРµСЂСЊС‚Рµ РґРѕРІРµСЂРёРµ Рє CA Рё SAN СЃРµСЂС‚РёС„РёРєР°С‚Р° СЃРµСЂРІРµСЂР°.');}
    on FormatException catch(e){setState(()=>_results[i]='INPUT ERROR\n${e.message}');}
    catch(e){setState(()=>_results[i]='ERROR\n$e');}
    finally{if(mounted)setState(()=>_busy.remove(i));}
  }

  @override
  Widget build(BuildContext context)=>Scaffold(
    appBar:AppBar(title:const Text('MEDIALOG SIGN  /  API CLIENT'),backgroundColor:Colors.white,bottom:PreferredSize(preferredSize:const Size.fromHeight(48),child:TabBar(controller:_tabs,isScrollable:true,tabAlignment:TabAlignment.start,tabs:_ops.map((o)=>Tab(text:o.title)).toList()))),
    body:Column(children:[
      Padding(padding:const EdgeInsets.fromLTRB(18,12,18,10),child:Row(children:[const Icon(Icons.dns_outlined,size:20),const SizedBox(width:10),const Text('SERVER',style:TextStyle(fontWeight:FontWeight.w800,fontSize:11)),const SizedBox(width:14),Expanded(child:TextField(controller:_server,decoration:const InputDecoration(isDense:true,border:OutlineInputBorder(),hintText:'https://server.example.local:8443'))),const SizedBox(width:10),const Tooltip(message:'HTTPS РѕР±СЏР·Р°С‚РµР»РµРЅ. РџСЂРѕРІРµСЂРєР° TLS РЅРµ РѕС‚РєР»СЋС‡Р°РµС‚СЃСЏ.',child:Icon(Icons.verified_user_outlined))])),
      const Divider(height:1),
      Expanded(child:TabBarView(controller:_tabs,children:List.generate(_ops.length,_operationView))),
    ]),
  );
  Widget _operationView(int i){
    final op=_ops[i];final result=_results[i];final running=_busy.contains(i);
    return SingleChildScrollView(padding:const EdgeInsets.all(22),child:Center(child:ConstrainedBox(constraints:const BoxConstraints(maxWidth:1050),child:Column(crossAxisAlignment:CrossAxisAlignment.stretch,children:[
      Row(children:[Container(padding:const EdgeInsets.symmetric(horizontal:10,vertical:6),decoration:BoxDecoration(color:op.mtls?Colors.orange.shade50:Colors.green.shade50,borderRadius:BorderRadius.circular(6)),child:Text(op.method,style:TextStyle(fontWeight:FontWeight.w800,color:op.mtls?Colors.deepOrange.shade800:Colors.green.shade800))),const SizedBox(width:12),Expanded(child:SelectableText(op.path,style:const TextStyle(fontFamily:'Consolas',fontWeight:FontWeight.w600))),if(op.mtls)const Chip(avatar:Icon(Icons.lock,size:15),label:Text('mTLS'))]),
      if(op.note.isNotEmpty)Padding(padding:const EdgeInsets.only(top:10),child:Text(op.note)),
      if(op.mtls)Container(margin:const EdgeInsets.only(top:12),padding:const EdgeInsets.all(12),decoration:BoxDecoration(color:Colors.amber.shade50,border:Border.all(color:Colors.amber.shade200),borderRadius:BorderRadius.circular(8)),child:const Text('РўСЂРµР±СѓРµС‚СЃСЏ mTLS. РџР°СЂР°РјРµС‚СЂС‹ Р·Р°РїСЂРѕСЃР° РґРѕСЃС‚СѓРїРЅС‹, РЅРѕ РѕС‚РїСЂР°РІРєР° Р±СѓРґРµС‚ РІРєР»СЋС‡РµРЅР° РїРѕСЃР»Рµ РїРѕРґРєР»СЋС‡РµРЅРёСЏ Р±РµР·РѕРїР°СЃРЅРѕРіРѕ Windows CNG transport.')),
      if(op.fields.isNotEmpty)...[const SizedBox(height:22),const Text('РџРђР РђРњР•РўР Р« Р—РђРџР РћРЎРђ',style:TextStyle(fontSize:11,fontWeight:FontWeight.w800,letterSpacing:1)),const SizedBox(height:12),...op.fields.map((f)=>Padding(padding:const EdgeInsets.only(bottom:12),child:TextField(controller:_field(i,f.name),minLines:f.multiline?3:1,maxLines:f.multiline?8:1,decoration:InputDecoration(labelText:f.label,border:const OutlineInputBorder(),suffixIcon:f.file?const Icon(Icons.insert_drive_file_outlined):null))))],
      Align(alignment:Alignment.centerLeft,child:FilledButton.icon(onPressed:running?null:()=>_run(i),icon:running?const SizedBox(width:16,height:16,child:CircularProgressIndicator(strokeWidth:2)):const Icon(Icons.play_arrow),label:Text(running?'Р’С‹РїРѕР»РЅСЏРµС‚СЃСЏвЂ¦':op.mtls?'РџСЂРѕРІРµСЂРёС‚СЊ mTLS-РѕРіСЂР°РЅРёС‡РµРЅРёРµ':'РћС‚РїСЂР°РІРёС‚СЊ Р·Р°РїСЂРѕСЃ'))),
      const SizedBox(height:24),const Divider(),
      Row(children:[const Expanded(child:Text('РћРўР’Р•Рў РЎР•Р Р’Р•Р Рђ',style:TextStyle(fontSize:11,fontWeight:FontWeight.w800,letterSpacing:1)),),IconButton(tooltip:'РљРѕРїРёСЂРѕРІР°С‚СЊ РѕС‚РІРµС‚',onPressed:result==null?null:()=>Clipboard.setData(ClipboardData(text:result)),icon:const Icon(Icons.copy,size:18)),IconButton(tooltip:'РћС‡РёСЃС‚РёС‚СЊ РѕС‚РІРµС‚',onPressed:result==null?null:()=>setState(()=>_results.remove(i)),icon:const Icon(Icons.delete_outline,size:18))]),
      Container(width:double.infinity,constraints:const BoxConstraints(minHeight:150),padding:const EdgeInsets.all(14),decoration:BoxDecoration(color:const Color(0xFF101820),borderRadius:BorderRadius.circular(8)),child:SelectableText(result??'Р—Р°РїСЂРѕСЃ РµС‰С‘ РЅРµ РІС‹РїРѕР»РЅСЏР»СЃСЏ.',style:const TextStyle(color:Color(0xFFE5EDF4),fontFamily:'Consolas',fontSize:12,height:1.45))),
    ]))));
  }
}

