/*
 * Copyright (c) 2022 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.carddav.resource;

import java.io.IOException;
import java.util.List;

import javax.xml.namespace.QName;
import javax.xml.stream.XMLStreamException;
import javax.xml.stream.XMLStreamWriter;

import org.apache.ibatis.session.SqlSession;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

import de.haumacher.phoneblock.analysis.NumberAnalyzer;
import de.haumacher.phoneblock.analysis.NumberBlock;
import de.haumacher.phoneblock.app.api.model.PhoneNumer;
import de.haumacher.phoneblock.carddav.schema.CardDavSchema;
import de.haumacher.phoneblock.db.BlockList;
import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.DBService;
import de.haumacher.phoneblock.db.SpamReports;
import de.haumacher.phoneblock.db.Users;
import ezvcard.VCard;
import ezvcard.VCardVersion;
import ezvcard.io.text.VCardReader;
import ezvcard.property.Telephone;
import jakarta.servlet.http.HttpServletRequest;
import jakarta.servlet.http.HttpServletResponse;

/**
 * {@link Resource} representing an individual entry in an {@link AddressBookResource}.
 */
public class AddressResource extends Resource {

	private static final Logger LOG = LoggerFactory.getLogger(AddressResource.class);

	private String _principal;

	private NumberBlock _block;

	/**
	 * Pre-rendered response fragments shared with all users of the same common
	 * list, or {@code null}, if this block is personal and rendered per request.
	 */
	private final BlockFragments _fragments;

	/**
	 * Creates a {@link AddressResource}.
	 *
	 * @param block The block of numbers represented by this resource.
	 * @param principal The user name of the address books owner.
	 */
	public AddressResource(NumberBlock block, String rootUrl, String resourcePath, String principal) {
		this(block, rootUrl, resourcePath, principal, null);
	}

	/**
	 * Creates a {@link AddressResource}.
	 *
	 * @param block The block of numbers represented by this resource.
	 * @param principal The user name of the address books owner.
	 * @param fragments Shared pre-rendered fragments of the block, or {@code null}.
	 */
	AddressResource(NumberBlock block, String rootUrl, String resourcePath, String principal, BlockFragments fragments) {
		super(rootUrl, resourcePath);
		_block = block;
		_principal = principal;
		_fragments = fragments;
	}

	public String getId() {
		return _block.getName();
	}

	@Override
	protected QName getResourceType() {
		return CardDavSchema.CARDDAV_ADDRESS_DATA;
	}

	@Override
	public String getEtag() {
		return _block.contentHash();
	}

	@Override
	public void get(HttpServletRequest req, HttpServletResponse resp) throws IOException {
		resp.setStatus(HttpServletResponse.SC_OK);
		resp.setContentType("text/x-vcard");
		resp.setCharacterEncoding("utf-8");
		resp.setHeader("ETag", quote(getEtag()));

		resp.getWriter().append(_block.vCardContent());
	}

	@Override
	protected void writePropstats(RenderContext ctx, MultiStatusWriter out, List<QName> properties)
			throws XMLStreamException, IOException {
		if (_fragments == null || !BlockFragments.isShareable(properties)) {
			super.writePropstats(ctx, out, properties);
			return;
		}

		byte[] fragment = _fragments.getPropfind(properties);
		if (fragment == null) {
			fragment = MultiStatusWriter.renderFragment(writer -> writePropstats(ctx, writer, properties));
			_fragments.putPropfind(properties, fragment);
		}
		out.writeRaw(fragment);
	}

	@Override
	protected void writeMultiGetPropstat(RenderContext ctx, MultiStatusWriter out, List<QName> properties)
			throws XMLStreamException, IOException {
		if (_fragments == null || !BlockFragments.isShareable(properties)) {
			super.writeMultiGetPropstat(ctx, out, properties);
			return;
		}

		byte[] fragment = _fragments.getMultiGet(properties);
		if (fragment == null) {
			fragment = MultiStatusWriter.renderFragment(writer -> writeMultiGetPropstat(ctx, writer, properties));
			_fragments.putMultiGet(properties, fragment);
		}
		out.writeRaw(fragment);
	}

	@Override
	public int fillProperty(RenderContext ctx, XMLStreamWriter writer, QName property)
			throws XMLStreamException {
		if (CardDavSchema.CARDDAV_ADDRESS_DATA.equals(property)) {
			writer.writeStartElement(CardDavSchema.CARDDAV_NS, "address-data");
			writer.writeCharacters(_block.vCardContent());
			writer.writeEndElement();
			return HttpServletResponse.SC_OK;
		}
		return super.fillProperty(ctx, writer, property);
	}

	@Override
	public void put(HttpServletRequest req, HttpServletResponse resp) throws IOException {
		VCardReader reader = new VCardReader(req.getReader(), VCardVersion.V3_0);
		VCard card = reader.readNext();
		if (card == null) {
			resp.setStatus(HttpServletResponse.SC_NOT_FOUND);
			return;
		}

		DB.retryOnDuplicate(() -> addToBlockList(card));

		resp.setStatus(HttpServletResponse.SC_NO_CONTENT);
	}

	/** Puts the number of the given card on the owner's block list. */
	private void addToBlockList(VCard card) {
		DB db = DBService.getInstance();
		try (SqlSession session = db.openSession()) {
			SpamReports spamreport = session.getMapper(SpamReports.class);
			BlockList blockList = session.getMapper(BlockList.class);
			Users users = session.getMapper(Users.class);

			long currentUser = users.getUserId(_principal);
			String dialPrefix = users.getDialPrefix(_principal);

			if (card.getTelephoneNumbers().size() > 1) {
				LOG.warn("Prevent putting card with multiple numbers: " + card);
			} else {
				for (Telephone phone : card.getTelephoneNumbers()) {
					String phoneText = phone.getText();

					PhoneNumer number = NumberAnalyzer.parsePhoneNumber(phoneText, dialPrefix);
					if (number == null) {
						continue;
					}
					String phoneId = NumberAnalyzer.getPhoneId(number);

					Boolean state = blockList.getPersonalizationState(currentUser, phoneId);
					if (state == null || !state.booleanValue()) {
						LOG.info("Adding to block list: " + phoneId);

						byte[] sha1 = NumberAnalyzer.getPhoneHash(number);
						long now = System.currentTimeMillis();

						// Replace an allow-list entry for the number.
						blockList.removePersonalization(currentUser, phoneId, now);
						if (blockList.addPersonalization(currentUser, phoneId, sha1, now) == 0) {
							// A concurrent request blocked the number after it was read above
							// (#520) and has already counted this user's vote.
							LOG.info("Number already blocked concurrently: " + phoneId);
							continue;
						}

						// One capped unit per user (the per-user evidence cap): a Fritz!Box-side
						// block is one user's vote, like a web rating, and LAST_ACTIVITY (set to
						// now by addPersonalization) lets later call top-ups stay consistent.
						db.processVotesAndPublish(spamreport, number, dialPrefix, 1, now);
					}
				}

				session.commit();

				// Ensure that the new number is added to the user's address book immediately.
				AddressBookCache.getInstance().flushUserCache(_principal);
			}
		}
	}

	@Override
	public void delete(HttpServletResponse resp) {
		// Cannot allow to delete a potential block of numbers.
		LOG.warn("Prevent deleting card: " + _block.getName());

		resp.setStatus(HttpServletResponse.SC_OK);
	}
}
