import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

class ServerTrustManager {
  static Future<String> installServerTrust(
    Uri serverAddress, {
    required Future<bool> Function(String sha256Fingerprint) confirmFingerprint,
  }) async {
    if (!Platform.isWindows) {
      throw UnsupportedError(
        'Установка доверия через Windows certificate store поддерживается только в Windows.',
      );
    }
    if (serverAddress.scheme != 'https' ||
        serverAddress.host.isEmpty ||
        serverAddress.userInfo.isNotEmpty) {
      throw const FormatException(
        'Укажите корректный HTTPS-адрес Signing Service.',
      );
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
      final request = await bootstrapClient
          .getUrl(endpoint)
          .timeout(const Duration(seconds: 12));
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
        throw const FormatException(
          'Некорректный ответ endpoint /api/v1/pki/root.',
        );
      }
      final rootPem = payload['certificatePem'] as String?;
      final issuingPem = payload['issuingCaCertificatePem'] as String?;
      final expectedFingerprint = _normalize(
        payload['sha256Fingerprint'] as String? ?? '',
      );
      final rootThumbprint = _normalize(payload['thumbprint'] as String? ?? '');
      if (rootPem == null ||
          issuingPem == null ||
          expectedFingerprint.length != 64 ||
          rootThumbprint.length != 40) {
        throw const FormatException(
          'Сервер не предоставил полную цепочку Medialog PKI.',
        );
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
      final rootPath =
          '${temporaryDirectory.path}${Platform.pathSeparator}medialog-root-ca.cer';
      final issuingPath =
          '${temporaryDirectory.path}${Platform.pathSeparator}medialog-issuing-ca.cer';
      await File(rootPath).writeAsBytes(decodePem(rootPem), flush: true);
      await File(issuingPath).writeAsBytes(decodePem(issuingPem), flush: true);

      final hashResult = await Process.run('certutil.exe', [
        '-hashfile',
        rootPath,
        'SHA256',
      ], runInShell: false);
      if (hashResult.exitCode != 0) {
        throw ProcessException(
          'certutil.exe',
          ['-hashfile', rootPath, 'SHA256'],
          hashResult.stderr.toString(),
          hashResult.exitCode,
        );
      }
      final actualFingerprint = _extractHash(hashResult.stdout.toString());
      if (actualFingerprint.isEmpty) {
        throw FormatException(
          'Не удалось вычислить SHA-256 Root CA.\n\n'
          '${await _buildCertificateDiagnostics(rootPath: rootPath, issuingPath: issuingPath, expectedSha256: expectedFingerprint, expectedSha1: rootThumbprint)}',
        );
      }

      final sha1Result = await Process.run('certutil.exe', [
        '-hashfile',
        rootPath,
        'SHA1',
      ], runInShell: false);
      final actualThumbprint = sha1Result.exitCode == 0
          ? _extractHash(sha1Result.stdout.toString())
          : '';

      if (actualFingerprint != expectedFingerprint ||
          actualThumbprint != rootThumbprint) {
        throw FormatException(
          'Отпечатки Root CA не совпадают. Сертификат НЕ будет добавлен '
          'в доверенные.\n'
          'SHA-256 сервера: $expectedFingerprint\n'
          'SHA-256 клиента: ${actualFingerprint.isEmpty ? "не вычислен" : actualFingerprint}\n'
          'SHA-1 сервера: $rootThumbprint\n'
          'SHA-1 клиента: ${actualThumbprint.isEmpty ? "не вычислен" : actualThumbprint}\n\n'
          '${await _buildCertificateDiagnostics(rootPath: rootPath, issuingPath: issuingPath, expectedSha256: expectedFingerprint, expectedSha1: rootThumbprint)}',
        );
      }

      final existingTrust = await Process.run('certutil.exe', [
        '-user',
        '-store',
        'Root',
        rootThumbprint,
      ], runInShell: false);
      final rootAlreadyTrusted =
          existingTrust.exitCode == 0 &&
          existingTrust.stdout.toString().toUpperCase().contains(
            rootThumbprint,
          );
      if (!rootAlreadyTrusted &&
          !await confirmFingerprint(expectedFingerprint)) {
        throw const FormatException(
          'Доверие не установлено: SHA-256 отпечаток не был подтверждён.',
        );
      }

      if (!rootAlreadyTrusted) {
        final rootInstall = await Process.run('certutil.exe', [
          '-user',
          '-addstore',
          '-f',
          'Root',
          rootPath,
        ], runInShell: false);
        if (rootInstall.exitCode != 0) {
          throw ProcessException(
            'certutil.exe',
            ['-user', '-addstore', '-f', 'Root', rootPath],
            rootInstall.stderr.toString(),
            rootInstall.exitCode,
          );
        }
      }

      final issuingInstall = await Process.run('certutil.exe', [
        '-user',
        '-addstore',
        '-f',
        'CA',
        issuingPath,
      ], runInShell: false);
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

  static String _extractHash(String output) {
    final lines = output
        .split(RegExp(r'\r?\n'))
        .map((line) => line.trim())
        .where(
          (line) => RegExp(r'^(?:[0-9a-fA-F]{2}\s*){1,32}$').hasMatch(line),
        );
    return lines.join().replaceAll(RegExp(r'\s'), '').toUpperCase();
  }

  static Future<String> _buildCertificateDiagnostics({
    required String rootPath,
    required String issuingPath,
    required String expectedSha256,
    required String expectedSha1,
  }) async {
    Future<String> describe(String title, String path) async {
      final dump = await Process.run('certutil.exe', [
        '-dump',
        path,
      ], runInShell: false);
      final sha1 = await Process.run('certutil.exe', [
        '-hashfile',
        path,
        'SHA1',
      ], runInShell: false);
      final sha256 = await Process.run('certutil.exe', [
        '-hashfile',
        path,
        'SHA256',
      ], runInShell: false);
      return [
        '===== $title =====',
        'FILE: $path',
        'SHA-1: ${sha1.exitCode == 0 ? _extractHash(sha1.stdout.toString()) : "ERROR: ${sha1.stderr}"}',
        'SHA-256: ${sha256.exitCode == 0 ? _extractHash(sha256.stdout.toString()) : "ERROR: ${sha256.stderr}"}',
        'CERTIFICATE DETAILS (certutil -dump):',
        dump.stdout.toString(),
        if (dump.stderr.toString().trim().isNotEmpty)
          'DUMP STDERR: ${dump.stderr}',
      ].join('\n');
    }

    final installed = await Process.run('certutil.exe', [
      '-user',
      '-store',
      'Root',
      expectedSha1,
    ], runInShell: false);

    return [
      'EXPECTED SERVER FINGERPRINTS',
      'SHA-1: $expectedSha1',
      'SHA-256: $expectedSha256',
      '',
      await describe('ROOT CA RECEIVED FROM SERVER', rootPath),
      '',
      await describe('ISSUING CA RECEIVED FROM SERVER', issuingPath),
      '',
      '===== ROOT CA IN CURRENT USER TRUST STORE =====',
      'certutil exit code: ${installed.exitCode}',
      installed.stdout.toString(),
      if (installed.stderr.toString().trim().isNotEmpty)
        'STORE STDERR: ${installed.stderr}',
    ].join('\n');
  }

  static String _normalize(String value) =>
      value.replaceAll(RegExp(r'[^0-9a-fA-F]'), '').toUpperCase();
}
