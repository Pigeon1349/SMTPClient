#include <iostream>
#include <string>
#include <vector>
#include <curl/curl.h>

struct EmailData {
    std::string smtp_server;
    int smtp_port;
    std::string username;
    std::string password;
    std::string from;
    std::vector<std::string> to;
    std::string subject;
    std::string body;
    std::vector<std::string> attachments;
};

static size_t read_callback(void* ptr, size_t size, size_t nmemb, void* userp) {
    FILE* f = (FILE*)userp;
    size_t n;

    if (size * nmemb < 1) return 0;

    n = fread(ptr, size, nmemb, f);
    return n;
}

FILE* safe_fopen(const char* filename, const char* mode) {
    FILE* file = nullptr;
    errno_t err = fopen_s(&file, filename, mode);
    if (err != 0) {
        return nullptr;
    }
    return file;
}

bool send_email(const EmailData& email) {
    CURL* curl;
    CURLcode res = CURLE_OK;
    struct curl_slist* recipients = NULL;

    curl = curl_easy_init();
    if (!curl) {
        std::cerr << "Ошибка инициализации CURL" << std::endl;
        return false;
    }

    std::string url = "smtp://" + email.smtp_server + ":" + std::to_string(email.smtp_port);
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_USERNAME, email.username.c_str());
    curl_easy_setopt(curl, CURLOPT_PASSWORD, email.password.c_str());
    curl_easy_setopt(curl, CURLOPT_MAIL_FROM, email.from.c_str());

    for (const auto& recipient : email.to) {
        recipients = curl_slist_append(recipients, recipient.c_str());
    }
    curl_easy_setopt(curl, CURLOPT_MAIL_RCPT, recipients);

    curl_mime* mime;
    curl_mimepart* part;

    mime = curl_mime_init(curl);
    part = curl_mime_addpart(mime);
    curl_mime_data(part, email.body.c_str(), CURL_ZERO_TERMINATED);
    curl_mime_type(part, "text/plain");

    for (const auto& attachment : email.attachments) {
        part = curl_mime_addpart(mime);
        FILE* test_file = safe_fopen(attachment.c_str(), "rb");
        if (test_file) {
            fclose(test_file);
            curl_mime_filedata(part, attachment.c_str());
            curl_mime_filename(part, attachment.c_str());
        }
        else {
            std::cerr << "Не удалось открыть файл: " << attachment << std::endl;
            curl_mime_free(mime);
            continue;
        }
    }

    curl_easy_setopt(curl, CURLOPT_MIMEPOST, mime);
    curl_easy_setopt(curl, CURLOPT_USE_SSL, CURLUSESSL_ALL);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(curl, CURLOPT_VERBOSE, 1L);
    res = curl_easy_perform(curl);

    curl_slist_free_all(recipients);
    curl_mime_free(mime);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        std::cerr << "Ошибка отправки: " << curl_easy_strerror(res) << std::endl;
        return false;
    }

    return true;
}

EmailData read_email_data() {
    EmailData email;

    std::cout << "SMTP сервер: ";
    std::getline(std::cin, email.smtp_server);

    std::cout << "Порт (обычно 465, 587 или 25): ";
    std::cin >> email.smtp_port;
    std::cin.ignore();

    std::cout << "Имя пользователя: ";
    std::getline(std::cin, email.username);

    std::cout << "Пароль: ";
    std::getline(std::cin, email.password);

    std::cout << "От кого: ";
    std::getline(std::cin, email.from);

    std::cout << "Кому (разделите запятыми): ";
    std::string recipients;
    std::getline(std::cin, recipients);

    size_t pos = 0;
    std::string token;
    while ((pos = recipients.find(',')) != std::string::npos) {
        token = recipients.substr(0, pos);
        email.to.push_back(token);
        recipients.erase(0, pos + 1);
    }
    if (!recipients.empty()) {
        email.to.push_back(recipients);
    }

    std::cout << "Тема: ";
    std::getline(std::cin, email.subject);

    std::cout << "Текст письма (завершите ввод строкой END на отдельной строке):\n";
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line == "END") break;
        email.body += line + "\n";
    }

    std::cout << "Вложения (пути к файлам, разделите запятыми): ";
    std::string attachments;
    std::getline(std::cin, attachments);

    pos = 0;
    while ((pos = attachments.find(',')) != std::string::npos) {
        token = attachments.substr(0, pos);
        email.attachments.push_back(token);
        attachments.erase(0, pos + 1);
    }
    if (!attachments.empty()) {
        email.attachments.push_back(attachments);
    }

    return email;
}

int main() {
    setlocale(LC_ALL, "Russian");
    curl_global_init(CURL_GLOBAL_DEFAULT);

    std::cout << "=== Отправка письма через SMTP ===\n" << std::endl;

    EmailData email = read_email_data();

    email.body = "Subject: " + email.subject + "\r\n\r\n" + email.body;

    if (send_email(email)) {
        std::cout << "\nПисьмо успешно отправлено!" << std::endl;
    }
    else {
        std::cout << "\nНе удалось отправить письмо." << std::endl;
    }

    curl_global_cleanup();

    return 0;
}