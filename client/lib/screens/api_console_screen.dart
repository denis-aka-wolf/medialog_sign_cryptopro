import 'dart:convert';
import 'dart:io';
import 'dart:math';
import 'dart:typed_data';

import 'package:flutter/services.dart';
import 'package:material_ui/material_ui.dart';

import '../services/native_mtls_client.dart';

class ApiConsoleScreen extends StatefulWidget {
  const ApiConsoleScreen({super.key});
  @override
  State<ApiConsoleScreen> createState() => _ApiConsoleScreenState();
}

class _Field {
  const _Field(
    this.name,
    this.label, {
    this.initial = '',
    this.multiline = false,
    this.file = false,
  });
  final String name, label, initial;
  final bool multiline, file;
}

class _Op {
  const _Op(
    this.title,
    this.method,
    this.path, {
    this.description = '',
    this.fields = const [],
    this.mtls = false,
    this.multipart = false,
    this.note = '',
  });
  final String title, method, path, description, note;
  final List<_Field> fields;
  final bool mtls, multipart;
}

final _ops = <_Op>[
  _Op(
    'Health',
    'GET',
    '/api/v1/health',
    description: 'Проверяет доступность Signing Service и возвращает состояние службы, версию и сведения об инициализации PKI. Используется для проверки соединения перед выполнением остальных операций.',
  ),
  _Op(
    'Enrollment complete',
    'POST',
    '/api/v1/enrollment/complete',
    description: 'Завершает регистрацию нового клиента по одноразовому invitation token. Передаёт токен приглашения и PKCS#10 CSR с публичным ключом клиента; сервер проверяет приглашение и выпускает клиентский сертификат.',
    fields: [
      _Field('invitationToken', 'Invitation token'),
      _Field('csrPem', 'CSR PEM', multiline: true),
    ],
    note: 'Анонимный endpoint. CSR содержит публичный ключ.',
  ),
  _Op(
    'Create invitation',
    'POST',
    '/api/v1/admin/clients/{clientId}/enrollment-invitations',
    description: 'Создаёт одноразовое приглашение на регистрацию для уже заведённого клиента. Используется администратором, чтобы разрешить клиенту получить сертификат; срок действия задаётся в минутах.',
    mtls: true,
    fields: [
      _Field('clientId', 'Client ID'),
      _Field('lifetimeMinutes', 'Lifetime minutes', initial: '15'),
    ],
  ),
  _Op(
    'List clients',
    'GET',
    '/api/v1/admin/clients',
    description: 'Возвращает список зарегистрированных клиентов, их идентификаторы и административные сведения. Используется для просмотра реестра и выбора клиента для дальнейшего управления.',
    mtls: true,
  ),
  _Op(
    'Create client',
    'POST',
    '/api/v1/admin/clients',
    description: 'Добавляет новую запись клиента в реестр и назначает ему начальные роли. Это предварительный шаг перед выпуском клиентского сертификата и подключением к операциям подписи.',
    mtls: true,
    fields: [
      _Field('displayName', 'Display name'),
      _Field(
        'roles',
        'Roles JSON array',
        initial: '["SigningOperator"]',
        multiline: true,
      ),
    ],
  ),
  _Op(
    'Client status',
    'PUT',
    '/api/v1/admin/clients/{clientId}/status',
    description: 'Изменяет состояние зарегистрированного клиента, например Active или Disabled. Используется для временного или постоянного запрета доступа без удаления записи из реестра.',
    mtls: true,
    fields: [
      _Field('clientId', 'Client ID'),
      _Field('status', 'Status', initial: 'Active'),
    ],
  ),
  _Op(
    'Client roles',
    'PUT',
    '/api/v1/admin/clients/{clientId}/roles',
    description: 'Заменяет набор ролей клиента. Роли определяют доступные ему операции, например SigningOperator для подписания или Admin для административного API.',
    mtls: true,
    fields: [
      _Field('clientId', 'Client ID'),
      _Field(
        'roles',
        'Roles JSON array',
        initial: '["SigningOperator"]',
        multiline: true,
      ),
    ],
  ),
  _Op(
    'Client certificates',
    'GET',
    '/api/v1/admin/clients/{clientId}/certificates',
    description: 'Показывает сертификаты, связанные с конкретной записью клиента. Нужен для проверки выданных сертификатов и контроля их жизненного цикла.',
    mtls: true,
    fields: [_Field('clientId', 'Client ID')],
  ),
  _Op(
    'Registry audit',
    'GET',
    '/api/v1/admin/registry/audit',
    description: 'Возвращает события аудита реестра: административные изменения и операции управления клиентами. Параметр limit ограничивает количество возвращаемых записей.',
    mtls: true,
    fields: [_Field('limit', 'Limit', initial: '100')],
  ),
  _Op(
    'PKI lifecycle status',
    'GET',
    '/api/v1/admin/pki/lifecycle',
    description: 'Возвращает состояние автоматического управления PKI: текущий серверный TLS-сертификат, сроки действия и сведения о последней ротации. Используется для проверки готовности и диагностики жизненного цикла сертификатов.',
    mtls: true,
    note: 'Требуется роль Admin и mTLS.',
  ),
  _Op(
    'Rotate server TLS certificate',
    'POST',
    '/api/v1/admin/pki/server-certificate/rotate',
    description: 'Принудительно выпускает и активирует новый серверный TLS-сертификат без перезапуска Signing Service. Операция административная, изменяет сертификат для новых TLS-соединений и записывает результат в аудит.',
    mtls: true,
    note: 'Необратимое изменение активного TLS-сертификата для новых соединений. Требуется роль Admin и mTLS. После выполнения переподключитесь к серверу и проверьте новый fingerprint.',
  ),
  _Op(
    'Admin status',
    'GET',
    '/api/v1/admin/status',
    description: 'Возвращает административную сводку состояния сервиса и его управляющих подсистем. Используется администратором для диагностики конфигурации и готовности компонентов.',
    mtls: true,
  ),
  _Op(
    'Admin diagnostics',
    'GET',
    '/api/v1/admin/diagnostics',
    description: 'Возвращает расширенную диагностику процесса Signing Service: Windows identity, конфигурацию и доступность CryptoPro Bridge, а также состояние хранилища сертификатов CurrentUser\\MY. Используется для проверки окружения службы и поиска причин degraded-состояния.',
    mtls: true,
    note: 'Требуется роль Admin и mTLS. Bridge probe выполняется отдельным запросом status.',
  ),
  _Op(
    'CryptoPro certificates',
    'GET',
    '/api/v1/admin/certificates',
    description: 'Получает список сертификатов, доступных серверной стороне через CryptoPro. Используется для выбора сертификата подписанта и диагностики доступности сертификатного хранилища.',
    mtls: true,
  ),
  _Op(
    'Get logging',
    'GET',
    '/api/v1/admin/logging',
    description: 'Читает текущие настройки журналирования сервиса. Позволяет проверить, включено ли дополнительное журналирование взаимодействий.',
    mtls: true,
  ),
  _Op(
    'Update logging',
    'PUT',
    '/api/v1/admin/logging',
    description: 'Изменяет настройки журналирования. Параметр interactionLoggingEnabled включает или отключает запись подробных событий взаимодействия.',
    mtls: true,
    fields: [
      _Field(
        'interactionLoggingEnabled',
        'Interaction logging enabled',
        initial: 'true',
      ),
    ],
  ),
  _Op(
    'Read logs',
    'GET',
    '/api/v1/admin/logs/{category}/{date}',
    description: 'Читает журнал выбранной категории за указанную дату. Используется для расследования ошибок и анализа работы службы; дата передаётся в формате yyyy-MM-dd.',
    mtls: true,
    fields: [
      _Field('category', 'Category', initial: 'service'),
      _Field(
        'date',
        'Date yyyy-MM-dd',
        initial: DateTime.now().toIso8601String().substring(0, 10),
      ),
    ],
  ),
  _Op(
    'Sign detached',
    'POST',
    '/api/v1/signatures/detached',
    description: 'Создаёт отсоединённую CMS/CAdES-подпись документа. Исходный документ остаётся отдельным файлом, а подпись возвращается отдельным бинарным файлом .p7s. Требуется сертификатный thumbprint; TSP URL необязателен.',
    mtls: true,
    multipart: true,
    fields: [
      _Field('document', 'Document file path', file: true),
      _Field('thumbprint', 'Certificate thumbprint'),
      _Field('profile', 'Profile', initial: 'CAdES-BES'),
      _Field('tspUrl', 'TSP URL (optional)'),
    ],
    note: 'multipart/form-data. Успешный ответ: бинарный .p7s.',
  ),
  _Op(
    'Sign attached',
    'POST',
    '/api/v1/signatures/attached',
    description: 'Создаёт присоединённую CMS/CAdES-подпись. Документ включается внутрь контейнера подписи, который возвращается как бинарный файл .p7m. Требуется сертификатный thumbprint; TSP URL необязателен.',
    mtls: true,
    multipart: true,
    fields: [
      _Field('document', 'Document file path', file: true),
      _Field('thumbprint', 'Certificate thumbprint'),
      _Field('profile', 'Profile', initial: 'CAdES-BES'),
      _Field('tspUrl', 'TSP URL (optional)'),
    ],
    note: 'multipart/form-data. Успешный ответ: бинарный .p7m.',
  ),
  _Op(
    'Verify detached',
    'POST',
    '/api/v1/signatures/verify/detached',
    description: 'Проверяет отсоединённую подпись .p7s относительно исходного документа. Передаёт оба файла; ответ содержит результат проверки, статус, сведения о подписанте и время подписания, если они доступны.',
    mtls: true,
    multipart: true,
    fields: [
      _Field('document', 'Original document path', file: true),
      _Field('signature', 'Signature .p7s path', file: true),
      _Field('profile', 'Profile', initial: 'CAdES-BES'),
    ],
    note: 'JSON response: valid, apiSucceeded, status, signerSubject, signingTime.',
  ),
  _Op(
    'Verify attached',
    'POST',
    '/api/v1/signatures/verify/attached',
    description: 'Проверяет присоединённую подпись .p7m, в которой исходный документ находится внутри контейнера. Возвращает результат проверки и сведения о подписанте, если они доступны.',
    mtls: true,
    multipart: true,
    fields: [
      _Field('signature', 'Signed .p7m path', file: true),
      _Field('profile', 'Profile', initial: 'CAdES-BES'),
    ],
    note: 'JSON response: valid, apiSucceeded, status, signerSubject, signingTime.',
  ),
];

class _ApiConsoleScreenState extends State<ApiConsoleScreen>
    with SingleTickerProviderStateMixin {
  final _server = TextEditingController(text: 'https://localhost:8443');
  late HttpClient _http;
  final _fields = <String, TextEditingController>{};
  final _results = <int, String>{};
  final _busy = <int>{};
  late final TabController _tabs;
  List<NativeClientCertificate> _certificates = [];
  String? _selectedThumbprint;
  String? _certificateLoadError;
  @override
  void initState() {
    super.initState();
    _http = _createHttpClient();
    _loadClientCertificates();
    _tabs = TabController(length: _ops.length, vsync: this);
    _tabs.addListener(() {
      if (mounted) setState(() {});
    });
    for (var i = 0; i < _ops.length; i++) {
      for (final f in _ops[i].fields) {
        _fields['$i:${f.name}'] = TextEditingController(text: f.initial);
      }
    }
  }

  Future<void> _loadClientCertificates() async {
    try {
      final values = await NativeMtlsClient.listClientCertificates();
      if (!mounted) return;
      setState(() {
        _certificates = values;
        if (_selectedThumbprint == null ||
            !values.any((c) => c.thumbprint == _selectedThumbprint)) {
          _selectedThumbprint = values.isEmpty ? null : values.first.thumbprint;
        }
        _certificateLoadError = null;
      });
    } catch (error) {
      if (mounted) setState(() => _certificateLoadError = error.toString());
    }
  }

  HttpClient _createHttpClient() =>
      HttpClient()..connectionTimeout = const Duration(seconds: 12);

  String _normalizeFingerprint(String value) =>
      value.replaceAll(RegExp(r'[^0-9a-fA-F]'), '').toUpperCase();

  Future<void> _establishServerTrust() async {
    final bootstrapClient = HttpClient()
      ..connectionTimeout = const Duration(seconds: 12)
      ..badCertificateCallback = (certificate, host, port) => true;
    Directory? temporaryDirectory;

    try {
      final uri = _uri('/api/v1/pki/root');
      final request = await bootstrapClient.getUrl(uri).timeout(
        const Duration(seconds: 12),
      );
      request.headers.set(HttpHeaders.acceptHeader, 'application/json');
      final response = await request.close().timeout(
        const Duration(seconds: 15),
      );
      final responseText = await utf8.decoder.bind(response).join();
      if (response.statusCode != HttpStatus.ok) {
        throw HttpException(
          'Сервер вернул HTTP ${response.statusCode} при получении публичной цепочки PKI.',
        );
      }

      final payload = jsonDecode(responseText);
      if (payload is! Map<String, dynamic>) {
        throw const FormatException('Некорректный ответ endpoint /api/v1/pki/root.');
      }

      final rootPem = payload['certificatePem'] as String?;
      final issuingPem = payload['issuingCaCertificatePem'] as String?;
      final expectedFingerprint = _normalizeFingerprint(
        payload['sha256Fingerprint'] as String? ?? '',
      );
      if (rootPem == null || issuingPem == null || expectedFingerprint.length != 64) {
        throw const FormatException('Сервер не предоставил полную цепочку Medialog PKI.');
      }

      Uint8List decodePem(String pem) {
        final base64Text = pem
            .replaceAll('-----BEGIN CERTIFICATE-----', '')
            .replaceAll('-----END CERTIFICATE-----', '')
            .replaceAll(RegExp(r'\\s'), '');
        return Uint8List.fromList(base64.decode(base64Text));
      }

      temporaryDirectory = await Directory.systemTemp.createTemp(
        'medialog-server-trust-',
      );
      final rootPath = '${temporaryDirectory.path}${Platform.pathSeparator}medialog-root-ca.cer';
      final issuingPath = '${temporaryDirectory.path}${Platform.pathSeparator}medialog-issuing-ca.cer';
      await File(rootPath).writeAsBytes(decodePem(rootPem), flush: true);
      await File(issuingPath).writeAsBytes(decodePem(issuingPem), flush: true);

      final hashResult = await Process.run(
        'certutil.exe',
        ['-hashfile', rootPath, 'SHA256'],
        runInShell: false,
      );
      if (hashResult.exitCode != 0) {
        throw ProcessException(
          'certutil.exe',
          ['-hashfile', rootPath, 'SHA256'],
          hashResult.stderr.toString(),
          hashResult.exitCode,
        );
      }
      final hashLines = hashResult.stdout
          .toString()
          .split(RegExp(r'\\r?\\n'))
          .map((line) => line.trim())
          .where((line) => RegExp(r'^(?:[0-9a-fA-F]{2}\\s*){1,16}  @override
  void dispose() {
    _tabs.dispose();
    _server.dispose();
    _http.close(force: true);
    for (final c in _fields.values) {
      c.dispose();
    }
    super.dispose();
  }

  Uri _uri(String path) {
    final base = Uri.tryParse(_server.text.trim());
    if (base == null ||
        base.scheme != 'https' ||
        !base.hasAuthority ||
        base.host.isEmpty ||
        base.userInfo.isNotEmpty ||
        base.query.isNotEmpty ||
        base.fragment.isNotEmpty) {
      throw const FormatException(
        'Введите корректный HTTPS URL Signing Service.',
      );
    }

    final relative = Uri.parse(path);
    final basePath = base.path.replaceFirst(RegExp(r'/+$'), '');
    return base.replace(
      path: '$basePath${relative.path}',
      query: relative.hasQuery ? relative.query : null,
      fragment: relative.hasFragment ? relative.fragment : null,
    );
  }

  String _path(int i) {
    var p = _ops[i].path;
    for (final f in _ops[i].fields) {
      if (p.contains('{${f.name}}')) {
        final v = _field(i, f.name).text.trim();
        if (v.isEmpty) throw FormatException('Заполните ${f.label}.');
        p = p.replaceAll('{${f.name}}', Uri.encodeComponent(v));
      }
    }
    if (_ops[i].title == 'Registry audit' &&
        _field(i, 'limit').text.trim().isNotEmpty) {
      p += '?limit=${Uri.encodeQueryComponent(_field(i, 'limit').text.trim())}';
    }
    return p;
  }

  Map<String, dynamic> _body(int i, _Op op) {
    final out = <String, dynamic>{};
    for (final f in op.fields) {
      final v = _field(i, f.name).text.trim();
      if (v.isEmpty ||
          ['clientId', 'limit', 'category', 'date'].contains(f.name))
        continue;
      if (f.name == 'lifetimeMinutes') {
        out[f.name] = int.tryParse(v) ?? 15;
      } else if (f.name == 'roles') {
        final x = jsonDecode(v);
        if (x is! List)
          throw const FormatException('Roles должны быть JSON-массивом.');
        out[f.name] = x;
      } else if (f.name == 'interactionLoggingEnabled') {
        if (v != 'true' && v != 'false')
          throw const FormatException('Допустимы true или false.');
        out[f.name] = v == 'true';
      } else {
        out[f.name] = v;
      }
    }
    return out;
  }

  Future<void> _multipart(HttpClientRequest req, int i, _Op op) async {
    final boundary =
        'medialog-${Random.secure().nextInt(1 << 32)}-${DateTime.now().microsecondsSinceEpoch}';
    req.headers.set(
      HttpHeaders.contentTypeHeader,
      'multipart/form-data; boundary=$boundary',
    );
    for (final f in op.fields) {
      final v = _field(i, f.name).text.trim();
      if (v.isEmpty && f.name == 'tspUrl') continue;
      if (v.isEmpty) throw FormatException('Заполните ${f.label}.');
      if (f.file) {
        final file = File(v);
        if (!await file.exists()) throw FormatException('Файл не найден: $v');
        final name = v.split(RegExp(r'[\\/]')).last.replaceAll('"', '');
        req.write(
          '--$boundary\r\nContent-Disposition: form-data; name="${f.name}"; filename="$name"\r\nContent-Type: application/octet-stream\r\n\r\n',
        );
        req.add(await file.readAsBytes());
        req.write('\r\n');
      } else {
        req.write(
          '--$boundary\r\nContent-Disposition: form-data; name="${f.name}"\r\n\r\n$v\r\n',
        );
      }
    }
    req.write('--$boundary--\r\n');
  }

  Future<Uint8List> _multipartBytes(int i, _Op op) async {
    final boundary =
        'medialog-${Random.secure().nextInt(1 << 32)}-${DateTime.now().microsecondsSinceEpoch}';
    final builder = BytesBuilder(copy: false);
    for (final f in op.fields) {
      final v = _field(i, f.name).text.trim();
      if (v.isEmpty && f.name == 'tspUrl') continue;
      if (v.isEmpty) throw FormatException('Заполните ${f.label}.');
      if (f.file) {
        final file = File(v);
        if (!await file.exists()) throw FormatException('Файл не найден: $v');
        final name = v.split(RegExp(r'[\\/]')).last.replaceAll('"', '');
        builder.add(
          utf8.encode(
            '--$boundary\r\nContent-Disposition: form-data; name="${f.name}"; filename="$name"\r\nContent-Type: application/octet-stream\r\n\r\n',
          ),
        );
        builder.add(await file.readAsBytes());
        builder.add(utf8.encode('\r\n'));
      } else {
        builder.add(
          utf8.encode(
            '--$boundary\r\nContent-Disposition: form-data; name="${f.name}"\r\n\r\n$v\r\n',
          ),
        );
      }
    }
    builder.add(utf8.encode('--$boundary--\r\n'));
    return builder.takeBytes();
  }

  Future<String> _response(List<int> bytes, String mime) async {
    if (bytes.isEmpty) return '(empty body)';
    if (mime.contains('json') || mime.startsWith('text/')) {
      final text = utf8.decode(bytes, allowMalformed: true);
      try {
        return const JsonEncoder.withIndent('  ').convert(jsonDecode(text));
      } catch (_) {
        return text;
      }
    }
    final extension = mime.contains('pkcs7-signature')
        ? 'p7s'
        : mime.contains('pkcs7-mime')
        ? 'p7m'
        : 'bin';
    final path =
        '${Directory.systemTemp.path}${Platform.pathSeparator}medialog-response-${DateTime.now().microsecondsSinceEpoch}.$extension';
    await File(path).writeAsBytes(bytes, flush: true);
    return 'Бинарный ответ: ${bytes.length} байт, MIME $mime. Файл сохранён: $path';
  }

  Future<void> _run(int i) async {
    final op = _ops[i];
    if (_busy.contains(i)) return;
    setState(() => _busy.add(i));
    try {
      final path = _path(i);
      final uri = _uri(path);
      if (op.mtls) {
        final thumbprint = _selectedThumbprint;
        if (thumbprint == null)
          throw const FormatException(
            'Нет сертификата с private key и clientAuth в CurrentUser\\\\MY. Для первого администратора сначала выполните AdminBootstrap.',
          );
        final headers = <String, String>{'Accept': '*/*'};
        Uint8List? body;
        if (op.multipart) {
          body = await _multipartBytes(i, op);
          final first = utf8.decode(
            body.take(100).toList(),
            allowMalformed: true,
          );
          final match = RegExp(r'^--(medialog-[^\r\n]+)').firstMatch(first);
          if (match == null)
            throw const FormatException(
              'Не удалось определить multipart boundary.',
            );
          headers['Content-Type'] =
              'multipart/form-data; boundary=${match.group(1)}';
        } else if (op.method != 'GET') {
          headers['Content-Type'] = 'application/json; charset=utf-8';
          body = Uint8List.fromList(utf8.encode(jsonEncode(_body(i, op))));
        }
        final native = await NativeMtlsClient.request(
          method: op.method,
          url: uri.toString(),
          thumbprint: thumbprint,
          headers: headers,
          body: body,
        );
        final status = native['statusCode'] as int? ?? 0;
        final rawHeaders = native['headers'] as String? ?? '';
        final bytes = (native['body'] as Uint8List?) ?? Uint8List(0);
        final mime =
            RegExp(
              r'^Content-Type:\s*([^;\r\n]+)',
              caseSensitive: false,
              multiLine: true,
            ).firstMatch(rawHeaders)?.group(1)?.trim() ??
            'unknown';
        final responseText = await _response(bytes, mime);
        setState(
          () => _results[i] =
              'HTTP $status\n$uri\nContent-Type: $mime\n\nHEADERS\n$rawHeaders\nBODY\n$responseText',
        );
        return;
      }
      final req = await _http
          .openUrl(op.method, uri)
          .timeout(const Duration(seconds: 12));
      req.headers.set(HttpHeaders.acceptHeader, '*/*');
      if (op.multipart) {
        await _multipart(req, i, op);
      } else if (op.method != 'GET') {
        req.headers.contentType = ContentType.json;
        req.write(jsonEncode(_body(i, op)));
      }
      final res = await req.close().timeout(const Duration(seconds: 35));
      final bytes = await res.fold<List<int>>(<int>[], (a, b) => a..addAll(b));
      final mime = res.headers.contentType?.mimeType ?? 'unknown';
      final headerLines = <String>[];
      res.headers.forEach((name, values) {
        headerLines.add('$name: ${values.join(', ')}');
      });
      final headers = headerLines.join('\n');
      final responseText = await _response(bytes, mime);
      setState(
        () => _results[i] =
            'HTTP ${res.statusCode} ${res.reasonPhrase}\n$uri\nContent-Type: $mime\n\nHEADERS\n$headers\n\nBODY\n$responseText',
      );
    } on SocketException catch (e) {
      setState(() => _results[i] = 'NETWORK ERROR\n${e.message}');
    } on HandshakeException catch (e) {
      setState(
        () => _results[i] =
            'TLS ERROR\n${e.message}\nПроверьте доверие к CA и SAN сертификата сервера.',
      );
    } on FormatException catch (e) {
      setState(() => _results[i] = 'INPUT ERROR\n${e.message}');
    } catch (e) {
      setState(() => _results[i] = 'ERROR\n$e');
    } finally {
      if (mounted) setState(() => _busy.remove(i));
    }
  }

  @override
  Widget build(BuildContext context) => Scaffold(
    appBar: AppBar(
      title: Row(
        children: [
          CustomPaint(
            size: const Size(38, 38),
            painter: _MedialogBrandMarkPainter(),
          ),
          const SizedBox(width: 12),
          const Text(
            'Medialog Sign CryptoPro',
            style: TextStyle(fontWeight: FontWeight.w800, letterSpacing: .1),
          ),
          const SizedBox(width: 14),
          Container(width: 1, height: 24, color: const Color(0xFFD8E2F0)),
          const SizedBox(width: 14),
          const Text(
            'ADMIN CONSOLE',
            style: TextStyle(
              fontSize: 11,
              fontWeight: FontWeight.w700,
              letterSpacing: 1.1,
              color: Color(0xFF526783),
            ),
          ),
        ],
      ),
      backgroundColor: Colors.white,
      surfaceTintColor: Colors.white,
      actions: [
        TextButton.icon(
          onPressed: _establishServerTrust,
          icon: const Icon(Icons.verified_user_outlined),
          label: const Text('Установить доверие'),
        ),
        const SizedBox(width: 8),
      ],
    ),
    body: Column(
      children: [
        Padding(
          padding: const EdgeInsets.fromLTRB(18, 12, 18, 8),
          child: Row(
            children: [
              const Icon(Icons.dns_outlined, size: 20),
              const SizedBox(width: 10),
              const Text(
                'SERVER',
                style: TextStyle(fontWeight: FontWeight.w800, fontSize: 11),
              ),
              const SizedBox(width: 14),
              Expanded(
                child: TextField(
                  controller: _server,
                  decoration: const InputDecoration(
                    isDense: true,
                    border: OutlineInputBorder(),
                    hintText: 'https://server.example.local:8443',
                  ),
                ),
              ),
              const SizedBox(width: 10),
              const Tooltip(
                message: 'HTTPS с системной проверкой TLS.',
                child: Icon(Icons.verified_user_outlined),
              ),
            ],
          ),
        ),
        Padding(
          padding: const EdgeInsets.fromLTRB(18, 0, 18, 10),
          child: Row(
            children: [
              const Icon(Icons.badge_outlined, size: 18),
              const SizedBox(width: 8),
              const Text(
                'mTLS CERT',
                style: TextStyle(fontSize: 10, fontWeight: FontWeight.w800),
              ),
              const SizedBox(width: 12),
              Expanded(
                child: DropdownButton<String>(
                  isExpanded: true,
                  value: _selectedThumbprint,
                  hint: Text(
                    _certificateLoadError == null
                        ? 'Нет сертификата clientAuth'
                        : 'Ошибка чтения хранилища',
                  ),
                  items: _certificates
                      .map(
                        (c) => DropdownMenuItem(
                          value: c.thumbprint,
                          child: Text(
                            '${c.subject} · ${c.thumbprint}',
                            overflow: TextOverflow.ellipsis,
                          ),
                        ),
                      )
                      .toList(),
                  onChanged: (v) => setState(() => _selectedThumbprint = v),
                ),
              ),
              IconButton(
                tooltip: 'Обновить сертификаты',
                onPressed: _loadClientCertificates,
                icon: const Icon(Icons.refresh, size: 19),
              ),
            ],
          ),
        ),
        const Divider(height: 1),
        _navigation(),
        const Divider(height: 1),
        Expanded(
          child: TabBarView(
            controller: _tabs,
            children: List.generate(_ops.length, _operationView),
          ),
        ),
      ],
    ),
  );
  Widget _navigation() => Padding(
    padding: const EdgeInsets.fromLTRB(12, 10, 12, 10),
    child: LayoutBuilder(
      builder: (context, constraints) {
        final columns = (constraints.maxWidth / 190).floor().clamp(2, 6);
        final itemWidth = (constraints.maxWidth - (columns - 1) * 8) / columns;
        return ConstrainedBox(
          constraints: const BoxConstraints(maxHeight: 132),
          child: SingleChildScrollView(
            child: Wrap(
              spacing: 8,
              runSpacing: 6,
              children: List.generate(_ops.length, (i) {
                final selected = _tabs.index == i;
                return SizedBox(
                  width: itemWidth,
                  height: 36,
                  child: Material(
                    color: selected
                        ? Theme.of(context).colorScheme.primaryContainer
                        : Theme.of(context).colorScheme.surfaceContainerHighest,
                    borderRadius: BorderRadius.circular(7),
                    child: InkWell(
                      borderRadius: BorderRadius.circular(7),
                      onTap: () => _tabs.animateTo(i),
                      child: Center(
                        child: Padding(
                          padding: const EdgeInsets.symmetric(horizontal: 6),
                          child: Text(
                            _ops[i].title,
                            maxLines: 1,
                            overflow: TextOverflow.ellipsis,
                            textAlign: TextAlign.center,
                            style: TextStyle(
                              fontSize: 12,
                              fontWeight: selected
                                  ? FontWeight.w800
                                  : FontWeight.w500,
                              color: selected
                                  ? Theme.of(context)
                                        .colorScheme
                                        .onPrimaryContainer
                                  : Theme.of(context)
                                        .colorScheme
                                        .onSurfaceVariant,
                            ),
                          ),
                        ),
                      ),
                    ),
                  ),
                );
              }),
            ),
          ),
        );
      },
    ),
  );

  Widget _operationView(int i) {
    final op = _ops[i];
    final result = _results[i];
    final running = _busy.contains(i);
    return SingleChildScrollView(
      padding: const EdgeInsets.all(22),
      child: Center(
        child: ConstrainedBox(
          constraints: const BoxConstraints(maxWidth: 1050),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              Row(
                children: [
                  Container(
                    padding: const EdgeInsets.symmetric(
                      horizontal: 10,
                      vertical: 6,
                    ),
                    decoration: BoxDecoration(
                      color: op.mtls
                          ? Colors.orange.shade50
                          : Colors.green.shade50,
                      borderRadius: BorderRadius.circular(6),
                    ),
                    child: Text(
                      op.method,
                      style: TextStyle(
                        fontWeight: FontWeight.w800,
                        color: op.mtls
                            ? Colors.deepOrange.shade800
                            : Colors.green.shade800,
                      ),
                    ),
                  ),
                  const SizedBox(width: 12),
                  Expanded(
                    child: SelectableText(
                      op.path,
                      style: const TextStyle(
                        fontFamily: 'Consolas',
                        fontWeight: FontWeight.w600,
                      ),
                    ),
                  ),
                  if (op.mtls)
                    const Chip(
                      avatar: Icon(Icons.lock, size: 15),
                      label: Text('mTLS'),
                    ),
                ],
              ),
              Padding(
                padding: const EdgeInsets.only(top: 12),
                child: Container(
                  width: double.infinity,
                  padding: const EdgeInsets.all(14),
                  decoration: BoxDecoration(
                    color: Theme.of(context)
                        .colorScheme
                        .surfaceContainerHighest,
                    borderRadius: BorderRadius.circular(8),
                  ),
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      const Text(
                        'НАЗНАЧЕНИЕ ENDPOINT',
                        style: TextStyle(
                          fontSize: 10,
                          fontWeight: FontWeight.w800,
                          letterSpacing: 1,
                        ),
                      ),
                      const SizedBox(height: 6),
                      Text(
                        op.description,
                        style: const TextStyle(height: 1.45),
                      ),
                      if (op.note.isNotEmpty) ...[
                        const SizedBox(height: 8),
                        Text(
                          op.note,
                          style: TextStyle(
                            fontSize: 12,
                            color: Theme.of(context)
                                .colorScheme
                                .onSurfaceVariant,
                          ),
                        ),
                      ],
                    ],
                  ),
                ),
              ),
              if (op.mtls)
                Container(
                  margin: const EdgeInsets.only(top: 12),
                  padding: const EdgeInsets.all(12),
                  decoration: BoxDecoration(
                    color: Colors.amber.shade50,
                    border: Border.all(color: Colors.amber.shade200),
                    borderRadius: BorderRadius.circular(8),
                  ),
                  child: const Text(
                    'Для mTLS используется выбранный сертификат из Windows CurrentUser\\\\MY. Закрытый ключ остаётся в Windows CNG и не экспортируется. Если сертификата ещё нет, выполните доверенную процедуру AdminBootstrap.',
                  ),
                ),
              if (op.fields.isNotEmpty) ...[
                const SizedBox(height: 22),
                const Text(
                  'ПАРАМЕТРЫ ЗАПРОСА',
                  style: TextStyle(
                    fontSize: 11,
                    fontWeight: FontWeight.w800,
                    letterSpacing: 1,
                  ),
                ),
                const SizedBox(height: 12),
                ...op.fields.map(
                  (f) => Padding(
                    padding: const EdgeInsets.only(bottom: 12),
                    child: TextField(
                      controller: _field(i, f.name),
                      minLines: f.multiline ? 3 : 1,
                      maxLines: f.multiline ? 8 : 1,
                      decoration: InputDecoration(
                        labelText: f.label,
                        border: const OutlineInputBorder(),
                        suffixIcon: f.file
                            ? const Icon(Icons.insert_drive_file_outlined)
                            : null,
                      ),
                    ),
                  ),
                ),
              ],
              Align(
                alignment: Alignment.centerLeft,
                child: FilledButton.icon(
                  onPressed: running ? null : () => _run(i),
                  icon: running
                      ? const SizedBox(
                          width: 16,
                          height: 16,
                          child: CircularProgressIndicator(strokeWidth: 2),
                        )
                      : const Icon(Icons.play_arrow),
                  label: Text(
                    running
                        ? 'Выполняется…'
                        : op.mtls
                        ? 'Отправить mTLS-запрос'
                        : 'Отправить запрос',
                  ),
                ),
              ),
              const SizedBox(height: 24),
              const Divider(),
              Row(
                children: [
                  const Expanded(
                    child: Text(
                      'ОТВЕТ СЕРВЕРА',
                      style: TextStyle(
                        fontSize: 11,
                        fontWeight: FontWeight.w800,
                        letterSpacing: 1,
                      ),
                    ),
                  ),
                  IconButton(
                    tooltip: 'Копировать ответ',
                    onPressed: result == null
                        ? null
                        : () => Clipboard.setData(ClipboardData(text: result)),
                    icon: const Icon(Icons.copy, size: 18),
                  ),
                  IconButton(
                    tooltip: 'Очистить ответ',
                    onPressed: result == null
                        ? null
                        : () => setState(() => _results.remove(i)),
                    icon: const Icon(Icons.delete_outline, size: 18),
                  ),
                ],
              ),
              Container(
                width: double.infinity,
                constraints: const BoxConstraints(minHeight: 150),
                padding: const EdgeInsets.all(14),
                decoration: BoxDecoration(
                  color: const Color(0xFF101820),
                  borderRadius: BorderRadius.circular(8),
                ),
                child: SelectableText(
                  result ?? 'Запрос ещё не выполнялся.',
                  style: const TextStyle(
                    color: Color(0xFFE5EDF4),
                    fontFamily: 'Consolas',
                    fontSize: 12,
                    height: 1.45,
                  ),
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }
}


class _MedialogBrandMarkPainter extends CustomPainter {
  @override
  void paint(Canvas canvas, Size size) {
    canvas.save();
    canvas.scale(size.width / 512);
    final shield = Path()
      ..moveTo(256, 35)
      ..lineTo(432, 111)
      ..lineTo(421, 286)
      ..cubicTo(410, 381, 346, 449, 256, 489)
      ..cubicTo(166, 449, 102, 381, 91, 286)
      ..lineTo(80, 111)
      ..close();
    final shieldPaint = Paint()
      ..shader = const LinearGradient(
        begin: Alignment.topLeft,
        end: Alignment.bottomRight,
        colors: [Color(0xFF12A5FF), Color(0xFF0758D8), Color(0xFF061B68)],
      ).createShader(const Rect.fromLTWH(70, 30, 380, 470));
    canvas.drawPath(shield, shieldPaint);
    canvas.drawPath(shield, Paint()
      ..style = PaintingStyle.stroke
      ..strokeWidth = 8
      ..color = const Color(0xFF38BFFF));
    final nib = Path()
      ..moveTo(256, 114)
      ..lineTo(181, 252)
      ..lineTo(224, 313)
      ..lineTo(256, 391)
      ..lineTo(288, 313)
      ..lineTo(331, 252)
      ..close();
    canvas.drawPath(nib, Paint()..color = const Color(0xFFF7FCFF));
    canvas.drawLine(
      const Offset(256, 116), const Offset(256, 385),
      Paint()..color = const Color(0xFF0874E8)..strokeWidth = 12..strokeCap = StrokeCap.round,
    );
    canvas.drawCircle(const Offset(256, 253), 24, Paint()..color = const Color(0xFF0755C8));
    canvas.drawCircle(const Offset(256, 253), 24, Paint()
      ..style = PaintingStyle.stroke..strokeWidth = 5..color = const Color(0xFFEAF8FF));
    final orbit = Path()
      ..moveTo(58, 327)
      ..cubicTo(132, 401, 296, 371, 432, 220)
      ..cubicTo(464, 184, 477, 147, 469, 118)
      ..cubicTo(453, 64, 369, 57, 306, 85);
    final orbitPaint = Paint()
      ..style = PaintingStyle.stroke
      ..strokeWidth = 25
      ..strokeCap = StrokeCap.round
      ..shader = const LinearGradient(
        begin: Alignment.centerLeft,
        end: Alignment.centerRight,
        colors: [Color(0xFF00D4FF), Color(0xFF168BFF), Color(0xFF062FBA)],
      ).createShader(const Rect.fromLTWH(40, 60, 460, 360));
    canvas.drawPath(orbit, orbitPaint);
    canvas.restore();
  }

  @override
  bool shouldRepaint(covariant CustomPainter oldDelegate) => false;
}
).hasMatch(line));
      final actualFingerprint = hashLines
          .join()
          .replaceAll(RegExp(r'\\s'), '')
          .toUpperCase();
      if (actualFingerprint != expectedFingerprint) {
        throw const FormatException(
          'SHA-256 отпечаток загруженного Root CA не совпадает с отпечатком, указанным сервером.',
        );
      }

      final confirmedFingerprint = TextEditingController();
      final confirmed = await showDialog<bool>(
        context: context,
        builder: (dialogContext) => AlertDialog(
          title: const Text('Подтверждение доверия к серверу'),
          content: Column(
            mainAxisSize: MainAxisSize.min,
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              const Text(
                'Сверьте SHA-256 ниже с отпечатком на итоговом экране установки сервера или полученным по другому доверенному каналу. Не подтверждайте отпечаток, полученный только из этого сетевого соединения.',
              ),
              const SizedBox(height: 12),
              SelectableText(
                expectedFingerprint,
                style: const TextStyle(
                  fontFamily: 'Consolas',
                  fontWeight: FontWeight.w700,
                ),
              ),
              const SizedBox(height: 14),
              TextField(
                controller: confirmedFingerprint,
                decoration: const InputDecoration(
                  labelText: 'Введите проверенный SHA-256 отпечаток',
                  border: OutlineInputBorder(),
                ),
              ),
            ],
          ),
          actions: [
            TextButton(
              onPressed: () => Navigator.pop(dialogContext, false),
              child: const Text('Отмена'),
            ),
            FilledButton(
              onPressed: () => Navigator.pop(
                dialogContext,
                _normalizeFingerprint(confirmedFingerprint.text) ==
                    expectedFingerprint,
              ),
              child: const Text('Подтвердить'),
            ),
          ],
        ),
      );
      confirmedFingerprint.dispose();
      if (confirmed != true) {
        throw const FormatException(
          'Доверие не установлено: отпечаток не подтверждён или не совпадает.',
        );
      }

      final rootInstall = await Process.run(
        'certutil.exe',
        ['-user', '-addstore', '-f', 'Root', rootPath],
        runInShell: false,
      );
      if (rootInstall.exitCode != 0) {
        throw ProcessException(
          'certutil.exe',
          ['-user', '-addstore', '-f', 'Root', rootPath],
          rootInstall.stderr.toString(),
          rootInstall.exitCode,
        );
      }

      final issuingInstall = await Process.run(
        'certutil.exe',
        ['-user', '-addstore', '-f', 'CA', issuingPath],
        runInShell: false,
      );
      if (issuingInstall.exitCode != 0) {
        throw ProcessException(
          'certutil.exe',
          ['-user', '-addstore', '-f', 'CA', issuingPath],
          issuingInstall.stderr.toString(),
          issuingInstall.exitCode,
        );
      }

      _http.close(force: true);
      _http = _createHttpClient();
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          const SnackBar(
            content: Text(
              'Доверие к Medialog Root CA установлено в хранилище текущего пользователя. Повторите проверку HTTPS.',
            ),
          ),
        );
      }
    } catch (error) {
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(content: Text('Не удалось установить доверие: $error')),
        );
      }
    } finally {
      bootstrapClient.close(force: true);
      if (temporaryDirectory != null && await temporaryDirectory.exists()) {
        await temporaryDirectory.delete(recursive: true);
      }
    }
  }

  TextEditingController _field(int i, String name) => _fields['$i:$name']!;
  @override
  void dispose() {
    _tabs.dispose();
    _server.dispose();
    _http.close(force: true);
    for (final c in _fields.values) {
      c.dispose();
    }
    super.dispose();
  }

  Uri _uri(String path) {
    final base = Uri.tryParse(_server.text.trim());
    if (base == null ||
        base.scheme != 'https' ||
        !base.hasAuthority ||
        base.host.isEmpty ||
        base.userInfo.isNotEmpty ||
        base.query.isNotEmpty ||
        base.fragment.isNotEmpty) {
      throw const FormatException(
        'Введите корректный HTTPS URL Signing Service.',
      );
    }

    final relative = Uri.parse(path);
    final basePath = base.path.replaceFirst(RegExp(r'/+$'), '');
    return base.replace(
      path: '$basePath${relative.path}',
      query: relative.hasQuery ? relative.query : null,
      fragment: relative.hasFragment ? relative.fragment : null,
    );
  }

  String _path(int i) {
    var p = _ops[i].path;
    for (final f in _ops[i].fields) {
      if (p.contains('{${f.name}}')) {
        final v = _field(i, f.name).text.trim();
        if (v.isEmpty) throw FormatException('Заполните ${f.label}.');
        p = p.replaceAll('{${f.name}}', Uri.encodeComponent(v));
      }
    }
    if (_ops[i].title == 'Registry audit' &&
        _field(i, 'limit').text.trim().isNotEmpty) {
      p += '?limit=${Uri.encodeQueryComponent(_field(i, 'limit').text.trim())}';
    }
    return p;
  }

  Map<String, dynamic> _body(int i, _Op op) {
    final out = <String, dynamic>{};
    for (final f in op.fields) {
      final v = _field(i, f.name).text.trim();
      if (v.isEmpty ||
          ['clientId', 'limit', 'category', 'date'].contains(f.name))
        continue;
      if (f.name == 'lifetimeMinutes') {
        out[f.name] = int.tryParse(v) ?? 15;
      } else if (f.name == 'roles') {
        final x = jsonDecode(v);
        if (x is! List)
          throw const FormatException('Roles должны быть JSON-массивом.');
        out[f.name] = x;
      } else if (f.name == 'interactionLoggingEnabled') {
        if (v != 'true' && v != 'false')
          throw const FormatException('Допустимы true или false.');
        out[f.name] = v == 'true';
      } else {
        out[f.name] = v;
      }
    }
    return out;
  }

  Future<void> _multipart(HttpClientRequest req, int i, _Op op) async {
    final boundary =
        'medialog-${Random.secure().nextInt(1 << 32)}-${DateTime.now().microsecondsSinceEpoch}';
    req.headers.set(
      HttpHeaders.contentTypeHeader,
      'multipart/form-data; boundary=$boundary',
    );
    for (final f in op.fields) {
      final v = _field(i, f.name).text.trim();
      if (v.isEmpty && f.name == 'tspUrl') continue;
      if (v.isEmpty) throw FormatException('Заполните ${f.label}.');
      if (f.file) {
        final file = File(v);
        if (!await file.exists()) throw FormatException('Файл не найден: $v');
        final name = v.split(RegExp(r'[\\/]')).last.replaceAll('"', '');
        req.write(
          '--$boundary\r\nContent-Disposition: form-data; name="${f.name}"; filename="$name"\r\nContent-Type: application/octet-stream\r\n\r\n',
        );
        req.add(await file.readAsBytes());
        req.write('\r\n');
      } else {
        req.write(
          '--$boundary\r\nContent-Disposition: form-data; name="${f.name}"\r\n\r\n$v\r\n',
        );
      }
    }
    req.write('--$boundary--\r\n');
  }

  Future<Uint8List> _multipartBytes(int i, _Op op) async {
    final boundary =
        'medialog-${Random.secure().nextInt(1 << 32)}-${DateTime.now().microsecondsSinceEpoch}';
    final builder = BytesBuilder(copy: false);
    for (final f in op.fields) {
      final v = _field(i, f.name).text.trim();
      if (v.isEmpty && f.name == 'tspUrl') continue;
      if (v.isEmpty) throw FormatException('Заполните ${f.label}.');
      if (f.file) {
        final file = File(v);
        if (!await file.exists()) throw FormatException('Файл не найден: $v');
        final name = v.split(RegExp(r'[\\/]')).last.replaceAll('"', '');
        builder.add(
          utf8.encode(
            '--$boundary\r\nContent-Disposition: form-data; name="${f.name}"; filename="$name"\r\nContent-Type: application/octet-stream\r\n\r\n',
          ),
        );
        builder.add(await file.readAsBytes());
        builder.add(utf8.encode('\r\n'));
      } else {
        builder.add(
          utf8.encode(
            '--$boundary\r\nContent-Disposition: form-data; name="${f.name}"\r\n\r\n$v\r\n',
          ),
        );
      }
    }
    builder.add(utf8.encode('--$boundary--\r\n'));
    return builder.takeBytes();
  }

  Future<String> _response(List<int> bytes, String mime) async {
    if (bytes.isEmpty) return '(empty body)';
    if (mime.contains('json') || mime.startsWith('text/')) {
      final text = utf8.decode(bytes, allowMalformed: true);
      try {
        return const JsonEncoder.withIndent('  ').convert(jsonDecode(text));
      } catch (_) {
        return text;
      }
    }
    final extension = mime.contains('pkcs7-signature')
        ? 'p7s'
        : mime.contains('pkcs7-mime')
        ? 'p7m'
        : 'bin';
    final path =
        '${Directory.systemTemp.path}${Platform.pathSeparator}medialog-response-${DateTime.now().microsecondsSinceEpoch}.$extension';
    await File(path).writeAsBytes(bytes, flush: true);
    return 'Бинарный ответ: ${bytes.length} байт, MIME $mime. Файл сохранён: $path';
  }

  Future<void> _run(int i) async {
    final op = _ops[i];
    if (_busy.contains(i)) return;
    setState(() => _busy.add(i));
    try {
      final path = _path(i);
      final uri = _uri(path);
      if (op.mtls) {
        final thumbprint = _selectedThumbprint;
        if (thumbprint == null)
          throw const FormatException(
            'Нет сертификата с private key и clientAuth в CurrentUser\\\\MY. Для первого администратора сначала выполните AdminBootstrap.',
          );
        final headers = <String, String>{'Accept': '*/*'};
        Uint8List? body;
        if (op.multipart) {
          body = await _multipartBytes(i, op);
          final first = utf8.decode(
            body.take(100).toList(),
            allowMalformed: true,
          );
          final match = RegExp(r'^--(medialog-[^\r\n]+)').firstMatch(first);
          if (match == null)
            throw const FormatException(
              'Не удалось определить multipart boundary.',
            );
          headers['Content-Type'] =
              'multipart/form-data; boundary=${match.group(1)}';
        } else if (op.method != 'GET') {
          headers['Content-Type'] = 'application/json; charset=utf-8';
          body = Uint8List.fromList(utf8.encode(jsonEncode(_body(i, op))));
        }
        final native = await NativeMtlsClient.request(
          method: op.method,
          url: uri.toString(),
          thumbprint: thumbprint,
          headers: headers,
          body: body,
        );
        final status = native['statusCode'] as int? ?? 0;
        final rawHeaders = native['headers'] as String? ?? '';
        final bytes = (native['body'] as Uint8List?) ?? Uint8List(0);
        final mime =
            RegExp(
              r'^Content-Type:\s*([^;\r\n]+)',
              caseSensitive: false,
              multiLine: true,
            ).firstMatch(rawHeaders)?.group(1)?.trim() ??
            'unknown';
        final responseText = await _response(bytes, mime);
        setState(
          () => _results[i] =
              'HTTP $status\n$uri\nContent-Type: $mime\n\nHEADERS\n$rawHeaders\nBODY\n$responseText',
        );
        return;
      }
      final req = await _http
          .openUrl(op.method, uri)
          .timeout(const Duration(seconds: 12));
      req.headers.set(HttpHeaders.acceptHeader, '*/*');
      if (op.multipart) {
        await _multipart(req, i, op);
      } else if (op.method != 'GET') {
        req.headers.contentType = ContentType.json;
        req.write(jsonEncode(_body(i, op)));
      }
      final res = await req.close().timeout(const Duration(seconds: 35));
      final bytes = await res.fold<List<int>>(<int>[], (a, b) => a..addAll(b));
      final mime = res.headers.contentType?.mimeType ?? 'unknown';
      final headerLines = <String>[];
      res.headers.forEach((name, values) {
        headerLines.add('$name: ${values.join(', ')}');
      });
      final headers = headerLines.join('\n');
      final responseText = await _response(bytes, mime);
      setState(
        () => _results[i] =
            'HTTP ${res.statusCode} ${res.reasonPhrase}\n$uri\nContent-Type: $mime\n\nHEADERS\n$headers\n\nBODY\n$responseText',
      );
    } on SocketException catch (e) {
      setState(() => _results[i] = 'NETWORK ERROR\n${e.message}');
    } on HandshakeException catch (e) {
      setState(
        () => _results[i] =
            'TLS ERROR\n${e.message}\nПроверьте доверие к CA и SAN сертификата сервера.',
      );
    } on FormatException catch (e) {
      setState(() => _results[i] = 'INPUT ERROR\n${e.message}');
    } catch (e) {
      setState(() => _results[i] = 'ERROR\n$e');
    } finally {
      if (mounted) setState(() => _busy.remove(i));
    }
  }

  @override
  Widget build(BuildContext context) => Scaffold(
    appBar: AppBar(
      title: Row(
        children: [
          CustomPaint(
            size: const Size(38, 38),
            painter: _MedialogBrandMarkPainter(),
          ),
          const SizedBox(width: 12),
          const Text(
            'Medialog Sign CryptoPro',
            style: TextStyle(fontWeight: FontWeight.w800, letterSpacing: .1),
          ),
          const SizedBox(width: 14),
          Container(width: 1, height: 24, color: const Color(0xFFD8E2F0)),
          const SizedBox(width: 14),
          const Text(
            'ADMIN CONSOLE',
            style: TextStyle(
              fontSize: 11,
              fontWeight: FontWeight.w700,
              letterSpacing: 1.1,
              color: Color(0xFF526783),
            ),
          ),
        ],
      ),
      backgroundColor: Colors.white,
      surfaceTintColor: Colors.white,
    ),
    body: Column(
      children: [
        Padding(
          padding: const EdgeInsets.fromLTRB(18, 12, 18, 8),
          child: Row(
            children: [
              const Icon(Icons.dns_outlined, size: 20),
              const SizedBox(width: 10),
              const Text(
                'SERVER',
                style: TextStyle(fontWeight: FontWeight.w800, fontSize: 11),
              ),
              const SizedBox(width: 14),
              Expanded(
                child: TextField(
                  controller: _server,
                  decoration: const InputDecoration(
                    isDense: true,
                    border: OutlineInputBorder(),
                    hintText: 'https://server.example.local:8443',
                  ),
                ),
              ),
              const SizedBox(width: 10),
              const Tooltip(
                message: 'HTTPS с системной проверкой TLS.',
                child: Icon(Icons.verified_user_outlined),
              ),
            ],
          ),
        ),
        Padding(
          padding: const EdgeInsets.fromLTRB(18, 0, 18, 10),
          child: Row(
            children: [
              const Icon(Icons.badge_outlined, size: 18),
              const SizedBox(width: 8),
              const Text(
                'mTLS CERT',
                style: TextStyle(fontSize: 10, fontWeight: FontWeight.w800),
              ),
              const SizedBox(width: 12),
              Expanded(
                child: DropdownButton<String>(
                  isExpanded: true,
                  value: _selectedThumbprint,
                  hint: Text(
                    _certificateLoadError == null
                        ? 'Нет сертификата clientAuth'
                        : 'Ошибка чтения хранилища',
                  ),
                  items: _certificates
                      .map(
                        (c) => DropdownMenuItem(
                          value: c.thumbprint,
                          child: Text(
                            '${c.subject} · ${c.thumbprint}',
                            overflow: TextOverflow.ellipsis,
                          ),
                        ),
                      )
                      .toList(),
                  onChanged: (v) => setState(() => _selectedThumbprint = v),
                ),
              ),
              IconButton(
                tooltip: 'Обновить сертификаты',
                onPressed: _loadClientCertificates,
                icon: const Icon(Icons.refresh, size: 19),
              ),
            ],
          ),
        ),
        const Divider(height: 1),
        _navigation(),
        const Divider(height: 1),
        Expanded(
          child: TabBarView(
            controller: _tabs,
            children: List.generate(_ops.length, _operationView),
          ),
        ),
      ],
    ),
  );
  Widget _navigation() => Padding(
    padding: const EdgeInsets.fromLTRB(12, 10, 12, 10),
    child: LayoutBuilder(
      builder: (context, constraints) {
        final columns = (constraints.maxWidth / 190).floor().clamp(2, 6);
        final itemWidth = (constraints.maxWidth - (columns - 1) * 8) / columns;
        return ConstrainedBox(
          constraints: const BoxConstraints(maxHeight: 132),
          child: SingleChildScrollView(
            child: Wrap(
              spacing: 8,
              runSpacing: 6,
              children: List.generate(_ops.length, (i) {
                final selected = _tabs.index == i;
                return SizedBox(
                  width: itemWidth,
                  height: 36,
                  child: Material(
                    color: selected
                        ? Theme.of(context).colorScheme.primaryContainer
                        : Theme.of(context).colorScheme.surfaceContainerHighest,
                    borderRadius: BorderRadius.circular(7),
                    child: InkWell(
                      borderRadius: BorderRadius.circular(7),
                      onTap: () => _tabs.animateTo(i),
                      child: Center(
                        child: Padding(
                          padding: const EdgeInsets.symmetric(horizontal: 6),
                          child: Text(
                            _ops[i].title,
                            maxLines: 1,
                            overflow: TextOverflow.ellipsis,
                            textAlign: TextAlign.center,
                            style: TextStyle(
                              fontSize: 12,
                              fontWeight: selected
                                  ? FontWeight.w800
                                  : FontWeight.w500,
                              color: selected
                                  ? Theme.of(context)
                                        .colorScheme
                                        .onPrimaryContainer
                                  : Theme.of(context)
                                        .colorScheme
                                        .onSurfaceVariant,
                            ),
                          ),
                        ),
                      ),
                    ),
                  ),
                );
              }),
            ),
          ),
        );
      },
    ),
  );

  Widget _operationView(int i) {
    final op = _ops[i];
    final result = _results[i];
    final running = _busy.contains(i);
    return SingleChildScrollView(
      padding: const EdgeInsets.all(22),
      child: Center(
        child: ConstrainedBox(
          constraints: const BoxConstraints(maxWidth: 1050),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              Row(
                children: [
                  Container(
                    padding: const EdgeInsets.symmetric(
                      horizontal: 10,
                      vertical: 6,
                    ),
                    decoration: BoxDecoration(
                      color: op.mtls
                          ? Colors.orange.shade50
                          : Colors.green.shade50,
                      borderRadius: BorderRadius.circular(6),
                    ),
                    child: Text(
                      op.method,
                      style: TextStyle(
                        fontWeight: FontWeight.w800,
                        color: op.mtls
                            ? Colors.deepOrange.shade800
                            : Colors.green.shade800,
                      ),
                    ),
                  ),
                  const SizedBox(width: 12),
                  Expanded(
                    child: SelectableText(
                      op.path,
                      style: const TextStyle(
                        fontFamily: 'Consolas',
                        fontWeight: FontWeight.w600,
                      ),
                    ),
                  ),
                  if (op.mtls)
                    const Chip(
                      avatar: Icon(Icons.lock, size: 15),
                      label: Text('mTLS'),
                    ),
                ],
              ),
              Padding(
                padding: const EdgeInsets.only(top: 12),
                child: Container(
                  width: double.infinity,
                  padding: const EdgeInsets.all(14),
                  decoration: BoxDecoration(
                    color: Theme.of(context)
                        .colorScheme
                        .surfaceContainerHighest,
                    borderRadius: BorderRadius.circular(8),
                  ),
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      const Text(
                        'НАЗНАЧЕНИЕ ENDPOINT',
                        style: TextStyle(
                          fontSize: 10,
                          fontWeight: FontWeight.w800,
                          letterSpacing: 1,
                        ),
                      ),
                      const SizedBox(height: 6),
                      Text(
                        op.description,
                        style: const TextStyle(height: 1.45),
                      ),
                      if (op.note.isNotEmpty) ...[
                        const SizedBox(height: 8),
                        Text(
                          op.note,
                          style: TextStyle(
                            fontSize: 12,
                            color: Theme.of(context)
                                .colorScheme
                                .onSurfaceVariant,
                          ),
                        ),
                      ],
                    ],
                  ),
                ),
              ),
              if (op.mtls)
                Container(
                  margin: const EdgeInsets.only(top: 12),
                  padding: const EdgeInsets.all(12),
                  decoration: BoxDecoration(
                    color: Colors.amber.shade50,
                    border: Border.all(color: Colors.amber.shade200),
                    borderRadius: BorderRadius.circular(8),
                  ),
                  child: const Text(
                    'Для mTLS используется выбранный сертификат из Windows CurrentUser\\\\MY. Закрытый ключ остаётся в Windows CNG и не экспортируется. Если сертификата ещё нет, выполните доверенную процедуру AdminBootstrap.',
                  ),
                ),
              if (op.fields.isNotEmpty) ...[
                const SizedBox(height: 22),
                const Text(
                  'ПАРАМЕТРЫ ЗАПРОСА',
                  style: TextStyle(
                    fontSize: 11,
                    fontWeight: FontWeight.w800,
                    letterSpacing: 1,
                  ),
                ),
                const SizedBox(height: 12),
                ...op.fields.map(
                  (f) => Padding(
                    padding: const EdgeInsets.only(bottom: 12),
                    child: TextField(
                      controller: _field(i, f.name),
                      minLines: f.multiline ? 3 : 1,
                      maxLines: f.multiline ? 8 : 1,
                      decoration: InputDecoration(
                        labelText: f.label,
                        border: const OutlineInputBorder(),
                        suffixIcon: f.file
                            ? const Icon(Icons.insert_drive_file_outlined)
                            : null,
                      ),
                    ),
                  ),
                ),
              ],
              Align(
                alignment: Alignment.centerLeft,
                child: FilledButton.icon(
                  onPressed: running ? null : () => _run(i),
                  icon: running
                      ? const SizedBox(
                          width: 16,
                          height: 16,
                          child: CircularProgressIndicator(strokeWidth: 2),
                        )
                      : const Icon(Icons.play_arrow),
                  label: Text(
                    running
                        ? 'Выполняется…'
                        : op.mtls
                        ? 'Отправить mTLS-запрос'
                        : 'Отправить запрос',
                  ),
                ),
              ),
              const SizedBox(height: 24),
              const Divider(),
              Row(
                children: [
                  const Expanded(
                    child: Text(
                      'ОТВЕТ СЕРВЕРА',
                      style: TextStyle(
                        fontSize: 11,
                        fontWeight: FontWeight.w800,
                        letterSpacing: 1,
                      ),
                    ),
                  ),
                  IconButton(
                    tooltip: 'Копировать ответ',
                    onPressed: result == null
                        ? null
                        : () => Clipboard.setData(ClipboardData(text: result)),
                    icon: const Icon(Icons.copy, size: 18),
                  ),
                  IconButton(
                    tooltip: 'Очистить ответ',
                    onPressed: result == null
                        ? null
                        : () => setState(() => _results.remove(i)),
                    icon: const Icon(Icons.delete_outline, size: 18),
                  ),
                ],
              ),
              Container(
                width: double.infinity,
                constraints: const BoxConstraints(minHeight: 150),
                padding: const EdgeInsets.all(14),
                decoration: BoxDecoration(
                  color: const Color(0xFF101820),
                  borderRadius: BorderRadius.circular(8),
                ),
                child: SelectableText(
                  result ?? 'Запрос ещё не выполнялся.',
                  style: const TextStyle(
                    color: Color(0xFFE5EDF4),
                    fontFamily: 'Consolas',
                    fontSize: 12,
                    height: 1.45,
                  ),
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }
}


class _MedialogBrandMarkPainter extends CustomPainter {
  @override
  void paint(Canvas canvas, Size size) {
    canvas.save();
    canvas.scale(size.width / 512);
    final shield = Path()
      ..moveTo(256, 35)
      ..lineTo(432, 111)
      ..lineTo(421, 286)
      ..cubicTo(410, 381, 346, 449, 256, 489)
      ..cubicTo(166, 449, 102, 381, 91, 286)
      ..lineTo(80, 111)
      ..close();
    final shieldPaint = Paint()
      ..shader = const LinearGradient(
        begin: Alignment.topLeft,
        end: Alignment.bottomRight,
        colors: [Color(0xFF12A5FF), Color(0xFF0758D8), Color(0xFF061B68)],
      ).createShader(const Rect.fromLTWH(70, 30, 380, 470));
    canvas.drawPath(shield, shieldPaint);
    canvas.drawPath(shield, Paint()
      ..style = PaintingStyle.stroke
      ..strokeWidth = 8
      ..color = const Color(0xFF38BFFF));
    final nib = Path()
      ..moveTo(256, 114)
      ..lineTo(181, 252)
      ..lineTo(224, 313)
      ..lineTo(256, 391)
      ..lineTo(288, 313)
      ..lineTo(331, 252)
      ..close();
    canvas.drawPath(nib, Paint()..color = const Color(0xFFF7FCFF));
    canvas.drawLine(
      const Offset(256, 116), const Offset(256, 385),
      Paint()..color = const Color(0xFF0874E8)..strokeWidth = 12..strokeCap = StrokeCap.round,
    );
    canvas.drawCircle(const Offset(256, 253), 24, Paint()..color = const Color(0xFF0755C8));
    canvas.drawCircle(const Offset(256, 253), 24, Paint()
      ..style = PaintingStyle.stroke..strokeWidth = 5..color = const Color(0xFFEAF8FF));
    final orbit = Path()
      ..moveTo(58, 327)
      ..cubicTo(132, 401, 296, 371, 432, 220)
      ..cubicTo(464, 184, 477, 147, 469, 118)
      ..cubicTo(453, 64, 369, 57, 306, 85);
    final orbitPaint = Paint()
      ..style = PaintingStyle.stroke
      ..strokeWidth = 25
      ..strokeCap = StrokeCap.round
      ..shader = const LinearGradient(
        begin: Alignment.centerLeft,
        end: Alignment.centerRight,
        colors: [Color(0xFF00D4FF), Color(0xFF168BFF), Color(0xFF062FBA)],
      ).createShader(const Rect.fromLTWH(40, 60, 460, 360));
    canvas.drawPath(orbit, orbitPaint);
    canvas.restore();
  }

  @override
  bool shouldRepaint(covariant CustomPainter oldDelegate) => false;
}
