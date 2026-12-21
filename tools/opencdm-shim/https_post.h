/* https_post.h — one blocking HTTPS POST, used for Widevine provisioning. */

#ifndef HTTPS_POST_H
#define HTTPS_POST_H

#include <string>

struct HttpsResult {
    long        status = 0;  /* HTTP status; 0 if the request never completed */
    std::string body;
    std::string error;       /* transport failure description; empty on success */
};

/* Returns false on transport failure (see error). TLS peer and host
 * verification are always on; non-https URLs are refused. */
bool https_post(const std::string& url, const std::string& body,
                const char* content_type, HttpsResult* out);

#endif /* HTTPS_POST_H */
