import 'package:flutter_test/flutter_test.dart';
import 'package:medialog_signing_client/models/health_response.dart';

void main() {
  test('parses the current Signing Service health contract', () {
    final result = HealthResponse.fromJson({
      'status': 'ok',
      'service': 'Medialog CryptoPro Signing Service',
      'version': '1.0.0',
      'pki': {
        'initialized': true,
        'rootCaThumbprint': 'ROOT',
        'issuingCaThumbprint': 'ISSUING',
        'serverCertificateThumbprint': 'SERVER',
      },
    });

    expect(result.isHealthy, isTrue);
    expect(result.service, 'Medialog CryptoPro Signing Service');
    expect(result.rootCaThumbprint, 'ROOT');
  });

  test('rejects a response without the PKI object', () {
    expect(
      () => HealthResponse.fromJson({
        'status': 'ok',
        'service': 'Signing Service',
      }),
      throwsFormatException,
    );
  });

  test('does not report an uninitialized PKI as healthy', () {
    final result = HealthResponse.fromJson({
      'status': 'ok',
      'service': 'Signing Service',
      'pki': {'initialized': false},
    });

    expect(result.isHealthy, isFalse);
  });
}
