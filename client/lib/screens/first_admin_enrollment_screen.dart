import 'dart:convert';
import 'dart:io';
import 'dart:math';
import 'package:material_ui/material_ui.dart';
import '../services/native_mtls_client.dart';
import '../services/server_trust_manager.dart';

class FirstAdminEnrollmentScreen extends StatefulWidget {
  const FirstAdminEnrollmentScreen({super.key, required this.initialServerAddress});
  final String initialServerAddress;
  @override
  State<FirstAdminEnrollmentScreen> createState() => _FirstAdminEnrollmentScreenState();
}

class _FirstAdminEnrollmentScreenState extends State<FirstAdminEnrollmentScreen> {
  late final TextEditingController server;
  final name = TextEditingController(text: 'Администратор');
  final token = TextEditingController();
  bool busy = false;
  String? status;
  String? pendingName;

  @override
  void initState() {
    super.initState();
    server = TextEditingController(text: widget.initialServerAddress);
    _loadPending();
    _loadLocalBootstrapToken();
  }

  @override
  void dispose() {
    server.dispose();
    name.dispose();
    token.dispose();
    super.dispose();
  }

  Future<void> _loadLocalBootstrapToken() async {
    if (!Platform.isWindows || token.text.trim().isNotEmpty) return;
    try {
      final programData = Platform.environment['ProgramData'];
      if (programData == null || programData.isEmpty) return;
      final path = programData + Platform.pathSeparator +
          'Medialog' + Platform.pathSeparator + 'SigningService' +
          Platform.pathSeparator + 'data' + Platform.pathSeparator +
          'first-admin-bootstrap.token';
      final file = File(path);
      if (!await file.exists()) return;
      final value = (await file.readAsString()).trim();
      if (value.length < 40 || value.length > 128 ||
          !RegExp(r'^[A-Za-z0-9_-]+
    final appData = Platform.environment['APPDATA'];
    final profile = Platform.environment['USERPROFILE'] ?? Directory.systemTemp.path;
    final root = appData != null && appData.isNotEmpty
        ? appData
        : profile + Platform.pathSeparator + '.medialog-signing-client';
    final dir = Directory(root + Platform.pathSeparator + 'Medialog' + Platform.pathSeparator + 'SigningClient');
    await dir.create(recursive: true);
    return File(dir.path + Platform.pathSeparator + 'first-admin-pending.json');
  }

  Future<void> _loadPending() async {
    try {
      final file = await _pendingFile();
      if (!await file.exists()) return;
      final data = jsonDecode(await file.readAsString());
      if (data is Map && data['server'] == server.text.trim() && data['csr'] is String && mounted) {
        setState(() => pendingName = data['name'] as String?);
      }
    } catch (_) {}
  }

  String _newId() {
    final r = Random.secure();
    return List.generate(16, (_) => r.nextInt(256).toRadixString(16).padLeft(2, '0')).join();
  }

  Future<Map<String, String>> _getPending(String serverAddress, String displayName) async {
    final file = await _pendingFile();
    if (await file.exists()) {
      try {
        final data = jsonDecode(await file.readAsString());
        if (data is Map && data['server'] == serverAddress && data['id'] is String &&
            data['csr'] is String && data['name'] is String) {
          return {'id': data['id'] as String, 'csr': data['csr'] as String, 'name': data['name'] as String};
        }
      } catch (_) {}
    }

    final id = _newId();
    final temp = await Directory.systemTemp.createTemp('medialog-first-admin-');
    try {
      final infPath = temp.path + Platform.pathSeparator + 'request.inf';
      final csrPath = temp.path + Platform.pathSeparator + 'request.csr';
      final inf = '''
[Version]
Signature="\$Windows NT\$"

[NewRequest]
Subject = "CN=Medialog Administrator Enrollment"
KeyAlgorithm = RSA
KeyLength = 3072
HashAlgorithm = sha256
ProviderName = "Microsoft Software Key Storage Provider"
KeySpec = 0
KeyContainer = "MedialogSignFirstAdmin-$id"
KeyUsage = 0x80
MachineKeySet = FALSE
Exportable = FALSE
RequestType = PKCS10
''';
      await File(infPath).writeAsString(inf, encoding: ascii, flush: true);
      final result = await Process.run('certreq.exe', ['-new', infPath, csrPath], runInShell: false);
      if (result.exitCode != 0 || !await File(csrPath).exists()) {
        throw ProcessException('certreq.exe', ['-new', infPath, csrPath],
            result.stdout.toString() + '\n' + result.stderr.toString(), result.exitCode);
      }
      final csr = await File(csrPath).readAsString();
      if (!csr.contains('CERTIFICATE REQUEST')) throw const FormatException('certreq.exe вернул некорректный CSR.');
      await file.writeAsString(jsonEncode({
        'id': id, 'server': serverAddress, 'name': displayName, 'csr': csr,
        'createdUtc': DateTime.now().toUtc().toIso8601String(),
      }), flush: true);
      if (mounted) setState(() => pendingName = displayName);
      return {'id': id, 'csr': csr, 'name': displayName};
    } finally {
      if (await temp.exists()) await temp.delete(recursive: true);
    }
  }

  Future<bool> _confirmFingerprint(String fingerprint) async {
    if (!mounted) return false;
    return await showDialog<bool>(
      context: context,
      barrierDismissible: false,
      builder: (ctx) => AlertDialog(
        title: const Text('Проверка доверия к серверу'),
        content: SizedBox(width: 560, child: Column(
          mainAxisSize: MainAxisSize.min, crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            const Text('Сверьте SHA-256 с отпечатком, показанным установщиком сервера или переданным по независимому доверенному каналу. После подтверждения Medialog Root CA будет добавлен в хранилище текущего пользователя Windows.'),
            const SizedBox(height: 12),
            const Text('SHA-256 Root CA'),
            SelectableText(fingerprint, style: const TextStyle(fontFamily: 'Consolas', fontWeight: FontWeight.w700)),
          ],
        )),
        actions: [
          TextButton(onPressed: () => Navigator.pop(ctx, false), child: const Text('Отклонить')),
          FilledButton(onPressed: () => Navigator.pop(ctx, true), child: const Text('Отпечаток проверен')),
        ],
      ),
    ) == true;
  }

  Future<void> _enroll() async {
    if (busy) return;
    if (!Platform.isWindows) return _error('Первичная регистрация поддерживается только в Windows.');
    final address = server.text.trim();
    final displayName = name.text.trim();
    final secret = token.text.trim();
    final uri = Uri.tryParse(address);
    if (uri == null || uri.scheme != 'https' || uri.host.isEmpty ||
        uri.userInfo.isNotEmpty || uri.query.isNotEmpty || uri.fragment.isNotEmpty) {
      return _error('Укажите корректный HTTPS-адрес Signing Service.');
    }
    if (displayName.isEmpty || displayName.length > 200) return _error('Имя должно содержать от 1 до 200 символов.');
    if (secret.length < 40 || secret.length > 128) return _error('Введите одноразовый код из установщика сервера.');

    setState(() { busy = true; status = 'Проверка доверия к серверу…'; });
    HttpClient? http;
    Directory? certDir;
    try {
      await ServerTrustManager.installServerTrust(uri, confirmFingerprint: _confirmFingerprint);
      if (!mounted) return;
      setState(() => status = 'Подготовка ключа CNG и запроса PKCS#10…');
      final pending = await _getPending(address, displayName);
      if (!mounted) return;
      final basePath = uri.path.replaceFirst(RegExp(r'/+$'), '');
      final endpoint = uri.replace(path: basePath + '/api/v1/enrollment/first-admin', query: null, fragment: null);
      setState(() => status = 'Отправка CSR на сервер…');
      http = HttpClient()..connectionTimeout = const Duration(seconds: 12);
      final request = await http.postUrl(endpoint).timeout(const Duration(seconds: 15));
      request.headers.contentType = ContentType.json;
      request.headers.set(HttpHeaders.acceptHeader, 'application/json');
      request.add(utf8.encode(jsonEncode({
        'bootstrapToken': secret, 'requestId': pending['id'],
        'displayName': pending['name'], 'csrPem': pending['csr'],
      })));
      final response = await request.close().timeout(const Duration(seconds: 35));
      final responseText = await utf8.decoder.bind(response).join();
      final payload = jsonDecode(responseText);
      if (payload is! Map<String, dynamic>) throw const FormatException('Некорректный JSON-ответ сервера.');
      if (response.statusCode != 200) {
        final message = payload['error']?.toString() ?? payload['title']?.toString() ?? responseText;
        throw HttpException('HTTP ' + response.statusCode.toString() + ': ' + message, uri: endpoint);
      }
      final pem = payload['certificatePem'] as String?;
      final thumb = (payload['thumbprint'] as String? ?? '').replaceAll(RegExp(r'[^0-9a-fA-F]'), '').toUpperCase();
      if (pem == null || thumb.length != 40) throw const FormatException('Сервер не вернул корректный клиентский сертификат.');

      var certificates = await NativeMtlsClient.listClientCertificates();
      if (!certificates.any((item) => item.thumbprint == thumb)) {
        setState(() => status = 'Установка публичного сертификата в Windows…');
        final b64 = pem.replaceAll('-----BEGIN CERTIFICATE-----', '')
            .replaceAll('-----END CERTIFICATE-----', '').replaceAll(RegExp(r'\s'), '');
        final der = base64.decode(b64);
        certDir = await Directory.systemTemp.createTemp('medialog-first-admin-cert-');
        final certPath = certDir.path + Platform.pathSeparator + 'first-admin.cer';
        await File(certPath).writeAsBytes(der, flush: true);
        final accepted = await Process.run('certreq.exe', ['-accept', '-user', certPath], runInShell: false);
        if (accepted.exitCode != 0) {
          throw ProcessException('certreq.exe', ['-accept', '-user', certPath],
              accepted.stdout.toString() + '\n' + accepted.stderr.toString(), accepted.exitCode);
        }
      }
      certificates = await NativeMtlsClient.listClientCertificates();
      if (!certificates.any((item) => item.thumbprint == thumb)) {
        throw StateError('Windows не подтвердил установку сертификата ' + thumb +
            '. Повторите запрос: сервер вернёт тот же сертификат.');
      }

      final pendingFile = await _pendingFile();
      if (await pendingFile.exists()) await pendingFile.delete();
      if (!mounted) return;
      setState(() { pendingName = null; status = 'Первый администратор зарегистрирован. Сертификат установлен.'; });
      token.clear();
      await showDialog<void>(context: context, builder: (ctx) => AlertDialog(
        title: const Text('Регистрация завершена'),
        content: SelectableText('Администратор: ' + pending['name']! + '\n' +
            'Client ID: ' + (payload['clientId']?.toString() ?? '') + '\n' +
            'Сертификат: ' + thumb + '\n' +
            'Действителен до: ' + (payload['notAfterUtc']?.toString() ?? '') + '\n\n' +
            'Закрытый ключ остался в Windows CNG на этом компьютере.'),
        actions: [FilledButton(onPressed: () => Navigator.pop(ctx), child: const Text('Готово'))],
      ));
    } catch (e) {
      if (mounted) setState(() => status = 'Ошибка: ' + e.toString());
    } finally {
      http?.close(force: true);
      if (certDir != null && await certDir.exists()) await certDir.delete(recursive: true);
      if (mounted) setState(() => busy = false);
    }
  }

  Future<void> _clearPending() async {
    final file = await _pendingFile();
    if (await file.exists()) await file.delete();
    if (mounted) setState(() { pendingName = null; status = 'Сохранённый запрос удалён. Следующая попытка создаст новый ключ.'; });
  }

  void _error(String message) => ScaffoldMessenger.of(context).showSnackBar(SnackBar(content: Text(message)));

  @override
  Widget build(BuildContext context) => Scaffold(
    appBar: AppBar(title: const Text('Первый администратор'), backgroundColor: Colors.white, surfaceTintColor: Colors.white),
    body: Center(child: ConstrainedBox(
      constraints: const BoxConstraints(maxWidth: 760),
      child: ListView(padding: const EdgeInsets.all(24), children: [
        const Text('Первичная регистрация администратора', style: TextStyle(fontSize: 24, fontWeight: FontWeight.w700)),
        const SizedBox(height: 8),
        const Text('Клиент создаст RSA-3072 ключ в Windows CNG с запретом экспорта, сформирует PKCS#10 CSR и отправит на сервер только публичный запрос. Закрытый ключ не покидает этот компьютер.'),
        const SizedBox(height: 22),
        TextField(controller: server, decoration: const InputDecoration(labelText: 'HTTPS-адрес Signing Service', border: OutlineInputBorder())),
        const SizedBox(height: 14),
        TextField(controller: name, maxLength: 200, decoration: const InputDecoration(labelText: 'Имя первого администратора', border: OutlineInputBorder())),
        const SizedBox(height: 14),
        TextField(controller: token, obscureText: true, enableSuggestions: false, autocorrect: false,
          decoration: const InputDecoration(labelText: 'Одноразовый код из установщика сервера', border: OutlineInputBorder())),
        if (pendingName != null) ...[
          const SizedBox(height: 14),
          Card(child: Padding(padding: const EdgeInsets.all(14), child: Row(children: [
            const Icon(Icons.pending_actions_outlined), const SizedBox(width: 10),
            Expanded(child: Text('Есть незавершённый запрос для «$pendingName». Повторная отправка использует тот же CSR и вернёт тот же сертификат.')),
            TextButton(onPressed: busy ? null : _clearPending, child: const Text('Создать новый')),
          ]))),
        ],
        const SizedBox(height: 18),
        FilledButton.icon(onPressed: busy ? null : _enroll,
          icon: busy ? const SizedBox(width: 18, height: 18, child: CircularProgressIndicator(strokeWidth: 2))
              : const Icon(Icons.admin_panel_settings_outlined),
          label: Text(busy ? 'Выполняется регистрация…' : 'Зарегистрировать первого администратора'),
          style: FilledButton.styleFrom(padding: const EdgeInsets.symmetric(vertical: 18))),
        if (status != null) ...[const SizedBox(height: 16), SelectableText(status!)],
      ]),
    )),
  );
}
).hasMatch(value)) {
        if (mounted) {
          setState(() => status =
              'Локальный файл BOOTSTRAP CODE найден, но его содержимое имеет неверный формат. Введите код вручную или проверьте установку сервера.');
        }
        return;
      }
      if (mounted && token.text.trim().isEmpty) {
        setState(() {
          token.text = value;
          status = 'BOOTSTRAP CODE автоматически загружен из локального хранилища сервера.';
        });
      }
    } on FileSystemException {
      if (mounted) {
        setState(() => status =
            'Файл BOOTSTRAP CODE найден, но текущая учётная запись Windows не имеет права его читать. Запустите клиент под учётной записью, которой выполнялась установка сервера, либо введите код вручную.');
      }
    } catch (_) {
      // Automatic discovery is best-effort; manual entry remains available.
    }
  }

  Future<File> _pendingFile() async {
    final appData = Platform.environment['APPDATA'];
    final profile = Platform.environment['USERPROFILE'] ?? Directory.systemTemp.path;
    final root = appData != null && appData.isNotEmpty
        ? appData
        : profile + Platform.pathSeparator + '.medialog-signing-client';
    final dir = Directory(root + Platform.pathSeparator + 'Medialog' + Platform.pathSeparator + 'SigningClient');
    await dir.create(recursive: true);
    return File(dir.path + Platform.pathSeparator + 'first-admin-pending.json');
  }

  Future<void> _loadPending() async {
    try {
      final file = await _pendingFile();
      if (!await file.exists()) return;
      final data = jsonDecode(await file.readAsString());
      if (data is Map && data['server'] == server.text.trim() && data['csr'] is String && mounted) {
        setState(() => pendingName = data['name'] as String?);
      }
    } catch (_) {}
  }

  String _newId() {
    final r = Random.secure();
    return List.generate(16, (_) => r.nextInt(256).toRadixString(16).padLeft(2, '0')).join();
  }

  Future<Map<String, String>> _getPending(String serverAddress, String displayName) async {
    final file = await _pendingFile();
    if (await file.exists()) {
      try {
        final data = jsonDecode(await file.readAsString());
        if (data is Map && data['server'] == serverAddress && data['id'] is String &&
            data['csr'] is String && data['name'] is String) {
          return {'id': data['id'] as String, 'csr': data['csr'] as String, 'name': data['name'] as String};
        }
      } catch (_) {}
    }

    final id = _newId();
    final temp = await Directory.systemTemp.createTemp('medialog-first-admin-');
    try {
      final infPath = temp.path + Platform.pathSeparator + 'request.inf';
      final csrPath = temp.path + Platform.pathSeparator + 'request.csr';
      final inf = '''
[Version]
Signature="\$Windows NT\$"

[NewRequest]
Subject = "CN=Medialog Administrator Enrollment"
KeyAlgorithm = RSA
KeyLength = 3072
HashAlgorithm = sha256
ProviderName = "Microsoft Software Key Storage Provider"
KeySpec = 0
KeyContainer = "MedialogSignFirstAdmin-$id"
KeyUsage = 0x80
MachineKeySet = FALSE
Exportable = FALSE
RequestType = PKCS10
''';
      await File(infPath).writeAsString(inf, encoding: ascii, flush: true);
      final result = await Process.run('certreq.exe', ['-new', infPath, csrPath], runInShell: false);
      if (result.exitCode != 0 || !await File(csrPath).exists()) {
        throw ProcessException('certreq.exe', ['-new', infPath, csrPath],
            result.stdout.toString() + '\n' + result.stderr.toString(), result.exitCode);
      }
      final csr = await File(csrPath).readAsString();
      if (!csr.contains('CERTIFICATE REQUEST')) throw const FormatException('certreq.exe вернул некорректный CSR.');
      await file.writeAsString(jsonEncode({
        'id': id, 'server': serverAddress, 'name': displayName, 'csr': csr,
        'createdUtc': DateTime.now().toUtc().toIso8601String(),
      }), flush: true);
      if (mounted) setState(() => pendingName = displayName);
      return {'id': id, 'csr': csr, 'name': displayName};
    } finally {
      if (await temp.exists()) await temp.delete(recursive: true);
    }
  }

  Future<bool> _confirmFingerprint(String fingerprint) async {
    if (!mounted) return false;
    return await showDialog<bool>(
      context: context,
      barrierDismissible: false,
      builder: (ctx) => AlertDialog(
        title: const Text('Проверка доверия к серверу'),
        content: SizedBox(width: 560, child: Column(
          mainAxisSize: MainAxisSize.min, crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            const Text('Сверьте SHA-256 с отпечатком, показанным установщиком сервера или переданным по независимому доверенному каналу. После подтверждения Medialog Root CA будет добавлен в хранилище текущего пользователя Windows.'),
            const SizedBox(height: 12),
            const Text('SHA-256 Root CA'),
            SelectableText(fingerprint, style: const TextStyle(fontFamily: 'Consolas', fontWeight: FontWeight.w700)),
          ],
        )),
        actions: [
          TextButton(onPressed: () => Navigator.pop(ctx, false), child: const Text('Отклонить')),
          FilledButton(onPressed: () => Navigator.pop(ctx, true), child: const Text('Отпечаток проверен')),
        ],
      ),
    ) == true;
  }

  Future<void> _enroll() async {
    if (busy) return;
    if (!Platform.isWindows) return _error('Первичная регистрация поддерживается только в Windows.');
    final address = server.text.trim();
    final displayName = name.text.trim();
    final secret = token.text.trim();
    final uri = Uri.tryParse(address);
    if (uri == null || uri.scheme != 'https' || uri.host.isEmpty ||
        uri.userInfo.isNotEmpty || uri.query.isNotEmpty || uri.fragment.isNotEmpty) {
      return _error('Укажите корректный HTTPS-адрес Signing Service.');
    }
    if (displayName.isEmpty || displayName.length > 200) return _error('Имя должно содержать от 1 до 200 символов.');
    if (secret.length < 40 || secret.length > 128) return _error('Введите одноразовый код из установщика сервера.');

    setState(() { busy = true; status = 'Проверка доверия к серверу…'; });
    HttpClient? http;
    Directory? certDir;
    try {
      await ServerTrustManager.installServerTrust(uri, confirmFingerprint: _confirmFingerprint);
      if (!mounted) return;
      setState(() => status = 'Подготовка ключа CNG и запроса PKCS#10…');
      final pending = await _getPending(address, displayName);
      if (!mounted) return;
      final basePath = uri.path.replaceFirst(RegExp(r'/+$'), '');
      final endpoint = uri.replace(path: basePath + '/api/v1/enrollment/first-admin', query: null, fragment: null);
      setState(() => status = 'Отправка CSR на сервер…');
      http = HttpClient()..connectionTimeout = const Duration(seconds: 12);
      final request = await http.postUrl(endpoint).timeout(const Duration(seconds: 15));
      request.headers.contentType = ContentType.json;
      request.headers.set(HttpHeaders.acceptHeader, 'application/json');
      request.add(utf8.encode(jsonEncode({
        'bootstrapToken': secret, 'requestId': pending['id'],
        'displayName': pending['name'], 'csrPem': pending['csr'],
      })));
      final response = await request.close().timeout(const Duration(seconds: 35));
      final responseText = await utf8.decoder.bind(response).join();
      final payload = jsonDecode(responseText);
      if (payload is! Map<String, dynamic>) throw const FormatException('Некорректный JSON-ответ сервера.');
      if (response.statusCode != 200) {
        final message = payload['error']?.toString() ?? payload['title']?.toString() ?? responseText;
        throw HttpException('HTTP ' + response.statusCode.toString() + ': ' + message, uri: endpoint);
      }
      final pem = payload['certificatePem'] as String?;
      final thumb = (payload['thumbprint'] as String? ?? '').replaceAll(RegExp(r'[^0-9a-fA-F]'), '').toUpperCase();
      if (pem == null || thumb.length != 40) throw const FormatException('Сервер не вернул корректный клиентский сертификат.');

      var certificates = await NativeMtlsClient.listClientCertificates();
      if (!certificates.any((item) => item.thumbprint == thumb)) {
        setState(() => status = 'Установка публичного сертификата в Windows…');
        final b64 = pem.replaceAll('-----BEGIN CERTIFICATE-----', '')
            .replaceAll('-----END CERTIFICATE-----', '').replaceAll(RegExp(r'\s'), '');
        final der = base64.decode(b64);
        certDir = await Directory.systemTemp.createTemp('medialog-first-admin-cert-');
        final certPath = certDir.path + Platform.pathSeparator + 'first-admin.cer';
        await File(certPath).writeAsBytes(der, flush: true);
        final accepted = await Process.run('certreq.exe', ['-accept', '-user', certPath], runInShell: false);
        if (accepted.exitCode != 0) {
          throw ProcessException('certreq.exe', ['-accept', '-user', certPath],
              accepted.stdout.toString() + '\n' + accepted.stderr.toString(), accepted.exitCode);
        }
      }
      certificates = await NativeMtlsClient.listClientCertificates();
      if (!certificates.any((item) => item.thumbprint == thumb)) {
        throw StateError('Windows не подтвердил установку сертификата ' + thumb +
            '. Повторите запрос: сервер вернёт тот же сертификат.');
      }

      final pendingFile = await _pendingFile();
      if (await pendingFile.exists()) await pendingFile.delete();
      if (!mounted) return;
      setState(() { pendingName = null; status = 'Первый администратор зарегистрирован. Сертификат установлен.'; });
      token.clear();
      await showDialog<void>(context: context, builder: (ctx) => AlertDialog(
        title: const Text('Регистрация завершена'),
        content: SelectableText('Администратор: ' + pending['name']! + '\n' +
            'Client ID: ' + (payload['clientId']?.toString() ?? '') + '\n' +
            'Сертификат: ' + thumb + '\n' +
            'Действителен до: ' + (payload['notAfterUtc']?.toString() ?? '') + '\n\n' +
            'Закрытый ключ остался в Windows CNG на этом компьютере.'),
        actions: [FilledButton(onPressed: () => Navigator.pop(ctx), child: const Text('Готово'))],
      ));
    } catch (e) {
      if (mounted) setState(() => status = 'Ошибка: ' + e.toString());
    } finally {
      http?.close(force: true);
      if (certDir != null && await certDir.exists()) await certDir.delete(recursive: true);
      if (mounted) setState(() => busy = false);
    }
  }

  Future<void> _clearPending() async {
    final file = await _pendingFile();
    if (await file.exists()) await file.delete();
    if (mounted) setState(() { pendingName = null; status = 'Сохранённый запрос удалён. Следующая попытка создаст новый ключ.'; });
  }

  void _error(String message) => ScaffoldMessenger.of(context).showSnackBar(SnackBar(content: Text(message)));

  @override
  Widget build(BuildContext context) => Scaffold(
    appBar: AppBar(title: const Text('Первый администратор'), backgroundColor: Colors.white, surfaceTintColor: Colors.white),
    body: Center(child: ConstrainedBox(
      constraints: const BoxConstraints(maxWidth: 760),
      child: ListView(padding: const EdgeInsets.all(24), children: [
        const Text('Первичная регистрация администратора', style: TextStyle(fontSize: 24, fontWeight: FontWeight.w700)),
        const SizedBox(height: 8),
        const Text('Клиент создаст RSA-3072 ключ в Windows CNG с запретом экспорта, сформирует PKCS#10 CSR и отправит на сервер только публичный запрос. Закрытый ключ не покидает этот компьютер.'),
        const SizedBox(height: 22),
        TextField(controller: server, decoration: const InputDecoration(labelText: 'HTTPS-адрес Signing Service', border: OutlineInputBorder())),
        const SizedBox(height: 14),
        TextField(controller: name, maxLength: 200, decoration: const InputDecoration(labelText: 'Имя первого администратора', border: OutlineInputBorder())),
        const SizedBox(height: 14),
        TextField(controller: token, obscureText: true, enableSuggestions: false, autocorrect: false,
          decoration: const InputDecoration(labelText: 'Одноразовый код из установщика сервера', border: OutlineInputBorder())),
        if (pendingName != null) ...[
          const SizedBox(height: 14),
          Card(child: Padding(padding: const EdgeInsets.all(14), child: Row(children: [
            const Icon(Icons.pending_actions_outlined), const SizedBox(width: 10),
            Expanded(child: Text('Есть незавершённый запрос для «$pendingName». Повторная отправка использует тот же CSR и вернёт тот же сертификат.')),
            TextButton(onPressed: busy ? null : _clearPending, child: const Text('Создать новый')),
          ]))),
        ],
        const SizedBox(height: 18),
        FilledButton.icon(onPressed: busy ? null : _enroll,
          icon: busy ? const SizedBox(width: 18, height: 18, child: CircularProgressIndicator(strokeWidth: 2))
              : const Icon(Icons.admin_panel_settings_outlined),
          label: Text(busy ? 'Выполняется регистрация…' : 'Зарегистрировать первого администратора'),
          style: FilledButton.styleFrom(padding: const EdgeInsets.symmetric(vertical: 18))),
        if (status != null) ...[const SizedBox(height: 16), SelectableText(status!)],
      ]),
    )),
  );
}
