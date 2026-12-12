/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.carddav.resource;

import java.io.IOException;

import javax.xml.namespace.QName;
import javax.xml.stream.XMLStreamException;
import javax.xml.stream.XMLStreamWriter;

import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

import de.haumacher.phoneblock.carddav.schema.CardDavSchema;
import jakarta.servlet.http.HttpServletRequest;
import jakarta.servlet.http.HttpServletResponse;

/**
 * Read-only {@link Resource} of the {@link PublicationContact} in an
 * {@link AddressBookResource}.
 *
 * <p>
 * Unlike an {@link AddressResource}, a PUT does not add anything to the user's blocklist
 * and a DELETE does not remove anything. Both are acknowledged and ignored, the same way a
 * DELETE of a number block is, so that a client does not retry.
 * </p>
 */
public class PublicationContactResource extends Resource {

	private static final Logger LOG = LoggerFactory.getLogger(PublicationContactResource.class);

	private final PublicationContact _contact;

	/**
	 * Creates a {@link PublicationContactResource}.
	 */
	PublicationContactResource(PublicationContact contact, String rootUrl, String resourcePath) {
		super(rootUrl, resourcePath);
		_contact = contact;
	}

	/**
	 * The contact represented by this resource.
	 */
	public PublicationContact getContact() {
		return _contact;
	}

	@Override
	protected QName getResourceType() {
		return CardDavSchema.CARDDAV_ADDRESS_DATA;
	}

	@Override
	public String getEtag() {
		return _contact.contentHash();
	}

	@Override
	public void get(HttpServletRequest req, HttpServletResponse resp) throws IOException {
		resp.setStatus(HttpServletResponse.SC_OK);
		resp.setContentType("text/x-vcard");
		resp.setCharacterEncoding("utf-8");
		resp.setHeader("ETag", quote(getEtag()));

		resp.getWriter().append(_contact.vCardContent());
	}

	@Override
	public int fillProperty(RenderContext ctx, XMLStreamWriter writer, QName property)
			throws XMLStreamException {
		if (CardDavSchema.CARDDAV_ADDRESS_DATA.equals(property)) {
			writer.writeStartElement(CardDavSchema.CARDDAV_NS, "address-data");
			writer.writeCharacters(_contact.vCardContent());
			writer.writeEndElement();
			return HttpServletResponse.SC_OK;
		}
		return super.fillProperty(ctx, writer, property);
	}

	@Override
	public void put(HttpServletRequest req, HttpServletResponse resp) throws IOException {
		// The contact carries no number, an edited copy must not end up in the blocklist.
		LOG.info("Ignoring PUT of publication contact: " + getResourcePath());

		resp.setStatus(HttpServletResponse.SC_NO_CONTENT);
	}

	@Override
	public void delete(HttpServletResponse resp) {
		LOG.info("Ignoring DELETE of publication contact: " + getResourcePath());

		resp.setStatus(HttpServletResponse.SC_OK);
	}
}
