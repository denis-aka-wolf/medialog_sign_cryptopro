import 'package:flutter/services.dart';

class NativeClientCertificate {
  const NativeClientCertificate({
    required this.thumbprint,
    required this.subject,
    required this.notAfterUtc,
  });
  final String thumbprint;
  final String subject;
  final String notAfterUtc;
  factory NativeClientCertificate.fromMap(Map<dynamic, dynamic> map) =>
      NativeClientCertificate(
        thumbprint: map['thumbprint'] as String? ?? '',
        subject: map['subject'] as String? ?? '',
        notAfterUtc: map['notAfterUtc'] as String? ?? '',
      );
}

class NativeMtlsClient {
  static const _channel = MethodChannel('medialog_signing_client/native_mtls');
  static Future<List<NativeClientCertificate>> listClientCertificates() async {
    final values = await _channel.invokeListMethod<dynamic>(
      'listClientCertificates',
    );
    return (values ?? const [])
        .whereType<Map>()
        .map(NativeClientCertificate.fromMap)
        .toList();
  }

  static Future<String> importPfx({
    required Uint8List pfx,
    required String password,
  }) async {
    final result = await _channel.invokeMapMethod<dynamic, dynamic>(
      'importPfx',
      {'pfx': pfx, 'password': password},
    );
    if (result == null || result['success'] != true) {
      throw StateError('Windows PFX import did not confirm success.');
    }
    final thumbprint = result['thumbprint'] as String? ?? '';
    if (thumbprint.isEmpty) {
      throw StateError(
        'Windows PFX import returned no certificate thumbprint.',
      );
    }
    return thumbprint;
  }

  static Future<Map<dynamic, dynamic>> request({
    required String method,
    required String url,
    required String thumbprint,
    required Map<String, String> headers,
    Uint8List? body,
  }) async {
    final result = await _channel.invokeMapMethod<dynamic, dynamic>('request', {
      'method': method,
      'url': url,
      'clientCertificateThumbprint': thumbprint,
      'headers': headers,
      'body': ?body,
    });
    if (result == null)
      throw StateError('Windows mTLS transport returned an empty response.');
    return result;
  }
}
