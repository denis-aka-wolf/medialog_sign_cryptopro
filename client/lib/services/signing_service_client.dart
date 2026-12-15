import 'dart:async';
import 'dart:convert';
import 'dart:io';

import '../models/health_response.dart';

class SigningServiceException implements Exception {
  const SigningServiceException(this.message, {this.statusCode});

  final String message;
  final int? statusCode;

  @override
  String toString() => message;
}

class SigningServiceClient {
  SigningServiceClient({HttpClient? httpClient})
    : _httpClient = httpClient ?? HttpClient();

  final HttpClient _httpClient;

  Uri healthUri(String serverAddress) {
    final value = serverAddress.trim();
    if (value.isEmpty) {
      throw const SigningServiceException('Укажите адрес Signing Service.');
    }

    final parsed = Uri.tryParse(value);
    if (parsed == null ||
        !parsed.hasAuthority ||
        parsed.host.isEmpty ||
        (parsed.scheme != 'https' && parsed.scheme != 'http') ||
        parsed.userInfo.isNotEmpty ||
        parsed.query.isNotEmpty ||
        parsed.fragment.isNotEmpty) {
      throw const SigningServiceException(
        'Введите корректный адрес сервера, например https://signing.example.local:8443.',
      );
    }

    if (parsed.scheme != 'https') {
      throw const SigningServiceException(
        'Signing Service должен использовать HTTPS. Незащищённый HTTP не поддерживается.',
      );
    }

    final basePath = parsed.path.replaceFirst(RegExp(r'/+$'), '');
    return parsed.replace(path: '$basePath/api/v1/health');
  }

  Future<HealthResponse> checkHealth(String serverAddress) async {
    final uri = healthUri(serverAddress);
    try {
      final request = await _httpClient
          .getUrl(uri)
          .timeout(const Duration(seconds: 10));
      request.headers.set(HttpHeaders.acceptHeader, 'application/json');
      final response = await request.close().timeout(
        const Duration(seconds: 15),
      );
      final body = await utf8.decoder.bind(response).join();

      if (response.statusCode != HttpStatus.ok) {
        throw SigningServiceException(
          'Сервер вернул HTTP ${response.statusCode}.',
          statusCode: response.statusCode,
        );
      }

      final decoded = jsonDecode(body);
      if (decoded is! Map<String, dynamic>) {
        throw const FormatException('Ожидался JSON-объект health response.');
      }
      return HealthResponse.fromJson(decoded);
    } on SigningServiceException {
      rethrow;
    } on HandshakeException {
      throw const SigningServiceException(
        'TLS handshake не выполнен. Проверьте сертификат сервера, цепочку доверия и имя узла.',
      );
    } on SocketException catch (error) {
      throw SigningServiceException(
        'Не удалось установить соединение: ${error.message}',
      );
    } on TimeoutException {
      throw const SigningServiceException(
        'Превышено время ожидания ответа Signing Service.',
      );
    } on FormatException {
      throw const SigningServiceException(
        'Сервер вернул некорректный JSON в health response.',
      );
    } on HttpException catch (error) {
      throw SigningServiceException('Ошибка HTTP: ${error.message}');
    }
  }

  void close() {
    _httpClient.close(force: true);
  }
}
