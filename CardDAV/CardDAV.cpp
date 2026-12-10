#include "CardDAV.h"

namespace Upp {

namespace {

constexpr const char *sPrincipalQuery =
	"<?xml version=\"1.0\" encoding=\"utf-8\"?>"
	"<D:propfind xmlns:D=\"DAV:\">"
	"<D:prop>"
	"<D:current-user-principal/>"
	"</D:prop>"
	"</D:propfind>";

constexpr const char *sAddressBookHomeQuery =
	"<?xml version=\"1.0\" encoding=\"utf-8\"?>"
	"<D:propfind xmlns:D=\"DAV:\" xmlns:C=\"urn:ietf:params:xml:ns:carddav\">"
	"<D:prop>"
	"<C:addressbook-home-set/>"
	"</D:prop>"
	"</D:propfind>";

constexpr const char *sAddressBookPropFind =
	"<?xml version=\"1.0\" encoding=\"utf-8\"?>"
	"<D:propfind xmlns:D=\"DAV:\" xmlns:C=\"urn:ietf:params:xml:ns:carddav\">"
	"<D:prop>"
	"<D:resourcetype/>"
	"<D:displayname/>"
	"<C:supported-address-data/>"
	"<C:addressbook-description/>"
	"</D:prop>"
	"</D:propfind>";

constexpr const char *sListContactsPropFind =
	"<?xml version=\"1.0\" encoding=\"utf-8\"?>"
	"<D:propfind xmlns:D=\"DAV:\">"
	"<D:prop>"
	"<D:getetag/>"
	"<D:resourcetype/>"
	"</D:prop>"
	"</D:propfind>";

constexpr const char *sAddressBookQuery =
	"<?xml version=\"1.0\" encoding=\"utf-8\"?>"
	"<C:addressbook-query xmlns:C=\"urn:ietf:params:xml:ns:carddav\">"
	"<D:prop xmlns:D=\"DAV:\">"
	"<D:getetag/>"
	"<C:address-data/>"
	"</D:prop>"
	"%s"
	"</C:addressbook-query>";

constexpr const char *sAddressBookMultiget =
	"<?xml version=\"1.0\" encoding=\"utf-8\"?>"
	"<C:addressbook-multiget xmlns:C=\"urn:ietf:params:xml:ns:carddav\" xmlns:D=\"DAV:\">"
	"<D:prop>"
	"<D:getetag/>"
	"<C:address-data/>"
	"</D:prop>"
	"%s"
	"</C:addressbook-multiget>";

constexpr const char *sTextMatchFilter =
	"<C:filter>"
	"<C:prop-filter name=\"FN\">"
	"<C:text-match collation=\"i;unicode-casemap\">%s</C:text-match>"
	"</C:prop-filter>"
	"</C:filter>";

String ExtractVCardUid(const String& vcard_data)
{
	String s = vcard_data;
	s.Replace("\r\n ", "");
	s.Replace("\r\n\t", "");
	s.Replace("\n ", "");
	s.Replace("\n\t", "");
	s.Replace("\r\n", "\n");
	for(const String& ln : Split(s, '\n', false)) {
		String t = TrimRight(ln);
		int col = t.Find(':');
		if(col <= 0)
			continue;
		String key = t.Left(col);
		int semi = key.Find(';');
		if(semi >= 0)
			key = key.Left(semi);
		int dot = key.Find('.');
		if(dot >= 0)
			key = key.Mid(dot + 1);
		if(ToUpper(key) == "UID") {
			String uid = TrimBoth(t.Mid(col + 1));
			if(!IsNull(uid) && uid.FindFirstOf(" \t\r\n/\\?#%") < 0)
				return uid;
		}
	}
	return Null;
}

String CardDavGetContactPath(const String& path, const String& vcard_data)
{
	if(path.EndsWith(".vcf"))
		return path;
	String uid = ExtractVCardUid(vcard_data);
	String card_id = Nvl(uid, (String) UuidValueGen().Get());
	if(!card_id.EndsWith(".vcf"))
		card_id << ".vcf";
	return path.EndsWith("/") ? path + card_id : path + "/" + card_id;
}

String BuildAddressBookFilterXml(const String& filter)
{
	if(IsNull(filter))
		return "<C:filter/>";
	if(TrimLeft(filter).StartsWith("<"))
		return filter;
	return Format(sTextMatchFilter, DeXml(filter));
}

String BuildMultiGetXml(const Vector<String>& event_urls)
{
    String hrefs;
    for(const String& url : event_urls)
        hrefs << "<D:href>" << DeXml(url) << "</D:href>";
    return Format(sAddressBookMultiget, hrefs);
}

}

CardDAVRequest::CardDAVRequest()
 : WebDAVRequest()
{
}

CardDAVRequest::CardDAVRequest(const String& host, int port)
 : WebDAVRequest(host, port)
{
}

CardDAVRequest::~CardDAVRequest()
{
}

void CardDAVRequest::StartGetCurrentUserPrincipal(const String& path)
{
	StartPropFind(Nvl(path, "/"), 0, sPrincipalQuery);
}

void CardDAVRequest::StartGetAddressBookHomeSet(const String& path)
{
	StartPropFind(path, 0, sAddressBookHomeQuery);
}

void CardDAVRequest::StartGetAddressBooks(const String& path)
{
	StartPropFind(path, 1, sAddressBookPropFind);
}

void CardDAVRequest::StartListContacts(const String& path)
{
	StartPropFind(path, 1, sListContactsPropFind);
}

void CardDAVRequest::StartGetContacts(const String& path, const String& filter)
{
	StartReport(path, Format(sAddressBookQuery, BuildAddressBookFilterXml(filter)));
	Header("Depth", "1");
}

void CardDAVRequest::StartGetContacts(const String& path, const Vector<String>& urls)
{
	StartReport(path, BuildMultiGetXml(urls));
	Header("Depth", "1");
}

void CardDAVRequest::StartAddContact(const String& path, const String& vcard_data)
{
	StartSaveFile(CardDavGetContactPath(path, vcard_data), vcard_data, "text/vcard; charset=utf-8");
}

void CardDAVRequest::StartUpdateContact(const String& path, const String& vcard_data, const String& etag)
{
	StartSaveFile(path, vcard_data, "text/vcard; charset=utf-8");
	if(!IsNull(etag))
		Header("If-Match", etag);
}

void CardDAVRequest::StartDeleteContact(const String& path, const String& etag)
{
	StartDelete(path);
	if(!IsNull(etag))
		Header("If-Match", etag);
}

void CardDAVRequest::StartGetContact(const String& path)
{
	StartLoadFile(path);
}

String CardDAVRequest::GetCurrentUserPrincipal(const String& path)
{
	StartGetCurrentUserPrincipal(path);
	return Execute();
}

String CardDAVRequest::GetAddressBookHomeSet(const String& path)
{
	StartGetAddressBookHomeSet(path);
	return Execute();
}

String CardDAVRequest::GetAddressBooks(const String& path)
{
	StartGetAddressBooks(path);
	return Execute();
}

String CardDAVRequest::ListContacts(const String& path)
{
	StartListContacts(path);
	return Execute();
}

String CardDAVRequest::GetContacts(const String& path, const String& filter)
{
	StartGetContacts(path, filter);
	return Execute();
}

String CardDAVRequest::GetContacts(const String& path, const Vector<String>& urls)
{
	StartGetContacts(path, urls);
	return Execute();
}

bool CardDAVRequest::AddContact(const String& path, const String& vcard_data)
{
	StartAddContact(path, vcard_data);
	Execute();
	return IsSuccess();
}

bool CardDAVRequest::UpdateContact(const String& path, const String& vcard_data, const String& etag)
{
	StartUpdateContact(path, vcard_data, etag);
	Execute();
	return IsSuccess();
}

bool CardDAVRequest::DeleteContact(const String& path, const String& etag)
{
	StartDeleteContact(path, etag);
	Execute();
	return IsSuccess();
}

String CardDAVRequest::GetContact(const String& path)
{
	StartGetContact(path);
	return Execute();
}

}