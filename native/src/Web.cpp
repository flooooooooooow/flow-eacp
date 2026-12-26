#include "Support.h"

#include <eacp/WebView/WebView.h>

using namespace flow;
using Graphics::WebView;

namespace
{
std::function<void(const std::string&)> sendText(EacpTextFn handler)
{
    return [handler](const std::string& value) { call(handler, value.c_str()); };
}
} // namespace

EacpWebView* eacp_web_new(bool debug)
{
    return guarded(__func__,
                   [&]
                   {
                       auto options = WebView::Options {};
                       options.debugConsole = debug;
                       return reinterpret_cast<EacpWebView*>(
                           own(std::make_unique<WebView>(std::move(options))));
                   });
}

void eacp_web_free(EacpWebView* web)
{
    release<WebView>(web, __func__, When::whenIdle);
}

void eacp_web_load_url(EacpWebView* web, const char* url)
{
    EACP_FIND(WebView, target, web);
    target->loadURL(text(url));
}

void eacp_web_load_html(EacpWebView* web, const char* html, const char* base_url)
{
    EACP_FIND(WebView, target, web);
    target->loadHTML(text(html), text(base_url));
}

void eacp_web_eval(EacpWebView* web, const char* script, EacpResultFn done)
{
    EACP_FIND(WebView, target, web);
    target->evaluateJavaScript(
        text(script),
        [done](const std::string& result, const std::string& error)
        { call(done, result.c_str(), error.c_str()); });
}

void eacp_web_on_message(EacpWebView* web, const char* name, EacpTextFn handler)
{
    EACP_FIND(WebView, target, web);
    target->addScriptMessageHandler(text(name), sendText(handler));
}

void eacp_web_add_script(EacpWebView* web, const char* source, bool at_document_start)
{
    EACP_FIND(WebView, target, web);
    target->addUserScript(text(source), at_document_start);
}

void eacp_web_on_loaded(EacpWebView* web, EacpTextFn handler)
{
    EACP_FIND(WebView, target, web);
    target->onNavigationFinished = sendText(handler);
}

void eacp_web_on_failed(EacpWebView* web, EacpTextFn handler)
{
    EACP_FIND(WebView, target, web);
    target->onNavigationFailed = sendText(handler);
}

void eacp_web_on_title(EacpWebView* web, EacpTextFn handler)
{
    EACP_FIND(WebView, target, web);
    target->onTitleChanged = sendText(handler);
}

void eacp_web_back(EacpWebView* web)
{
    EACP_FIND(WebView, target, web);
    target->goBack();
}

void eacp_web_forward(EacpWebView* web)
{
    EACP_FIND(WebView, target, web);
    target->goForward();
}

void eacp_web_reload(EacpWebView* web)
{
    EACP_FIND(WebView, target, web);
    target->reload();
}

const char* eacp_web_url(EacpWebView* web)
{
    EACP_FIND(WebView, target, web, copyOut(""));
    return copyOut(target->getURL());
}

const char* eacp_web_title(EacpWebView* web)
{
    EACP_FIND(WebView, target, web, copyOut(""));
    return copyOut(target->getTitle());
}

void eacp_web_set_zoom(EacpWebView* web, double level)
{
    EACP_FIND(WebView, target, web);
    target->setZoom(level);
}
