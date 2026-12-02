import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

class ServerTrustManager {
  static Future<String> installServerTrust(
    Uri serverAddress, {
    required Future<bool> Function(String sha256Fingerprint)
        confirmFingerprint,
  }) async {
    if (!Platform.isWindows) {
      throw UnsupportedError('Установка доверия через Windows certificate store поддерживается только в Windows.');
    }
    if (serverAddress.scheme != 'https' ||
        serverAddress.host.isEmpty ||
        serverAddress.userInfo.isNotEmpty) {
      throw const FormatException('Укажите корректный HTTPS-адрес Signing Service.');
    }

    final basePath = serverAddress.path.replaceFirst(RegExp(r'/+$'), '');
    final endpoint = serverAddress.replace(
      path: '$basePath/api/v1/pki/root',
      query: null,
      fragment: null,
    );
    final bootstrapClient = HttpClient()
      ..connectionTimeout = const Duration(seconds: 12)
      ..badCertificateCallback = (certificate, host, port) => true;
    Directory? temporaryDirectory;

    try {
      final request = await bootstrapClient.getUrl(endpoint).timeout(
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
          uri: endpoint,
        );
      }

      final payload = jsonDecode(responseText);
      if (payload is! Map<String, dynamic>) {
        throw const FormatException('Некорректный ответ endpoint /api/v1/pki/root.');
      }
      final rootPem = payload['certificatePem'] as String?;
      final issuingPem = payload['issuingCaCertificatePem'] as String?;
      final expectedFingerprint = _normalize(
        payload['sha256Fingerprint'] as String? ?? '',
      );
      final rootThumbprint = _normalize(payload['thumbprint'] as String? ?? '');
      if (rootPem == null || issuingPem == null ||
          expectedFingerprint.length != 64 || rootThumbprint.length != 40) {
        throw const FormatException('Сервер не предоставил полную цепочку Medialog PKI.');
      }

      Uint8List decodePem(String pem) {
        final base64Text = pem
            .replaceAll('-----BEGIN CERTIFICATE-----', '')
            .replaceAll('-----END CERTIFICATE-----', '')
            .replaceAll(RegExp(r'\s'), '');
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
          .split(RegExp(r'\r?\n'))
          .map((line) => line.trim())
          .where((line) => RegExp(r'^(?:[0-9a-fA-F]{2}\s*){1,16}$').hasMatch(line));
      final actualFingerprint = hashLines
          .join()
          .replaceAll(RegExp(r'\s'), '')
          .toUpperCase();
      if (actualFingerprint != expectedFingerprint) {
        throw const FormatException(
          'SHA-256 отпечаток загруженного Root CA не совпадает с отпечатком, указанным сервером.',
        );
      }

      final existingTrust = await Process.run(
        'certutil.exe',
        ['-user', '-store', 'Root', rootThumbprint],
        runInShell: false,
      );
      final rootAlreadyTrusted = existingTrust.exitCode == 0 &&
          existingTrust.stdout.toString().toUpperCase().contains(rootThumbprint);
      if (!rootAlreadyTrusted && !await confirmFingerprint(expectedFingerprint)) {
        throw const FormatException(
          'Доверие не установлено: SHA-256 отпечаток не был подтверждён.',
        );
      }

      if (!rootAlreadyTrusted) {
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

      return expectedFingerprint;
    } finally {
      bootstrapClient.close(force: true);
      if (temporaryDirectory != null && await temporaryDirectory.exists()) {
        await temporaryDirectory.delete(recursive: true);
      }
    }
  }

  static String _normalize(String value) =>
      value.replaceAll(RegExp(r'[^0-9a-fA-F]'), '').toUpperCase();
}
