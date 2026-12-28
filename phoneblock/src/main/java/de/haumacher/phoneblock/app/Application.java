/*
 * Copyright (c) 2022 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.util.HashMap;
import java.util.Map;
import java.util.Properties;

import javax.naming.Context;
import javax.naming.InitialContext;
import javax.naming.NamingException;

import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.tinylog.configuration.Configuration;

import de.haumacher.mailcheck.DisposableListService;
import de.haumacher.mailcheck.db.MailCheckPropertyStore;
import de.haumacher.mailcheck.EMailCheckService;
import de.haumacher.mailcheck.scraper.DisposableScraperService;
import de.haumacher.phoneblock.ab.CallRetentionService;
import de.haumacher.phoneblock.ab.SipService;
import de.haumacher.phoneblock.carddav.resource.AddressBookCache;
import de.haumacher.phoneblock.crawl.CrawlerService;
import de.haumacher.phoneblock.crawl.FetchService;
import de.haumacher.phoneblock.credits.ImapService;
import de.haumacher.phoneblock.db.DBHealthMonitor;
import de.haumacher.phoneblock.db.DBService;
import de.haumacher.phoneblock.diag.DiagnosticsService;
import de.haumacher.phoneblock.diag.NotificationService;
import de.haumacher.phoneblock.dns.DnsService;
import de.haumacher.phoneblock.exchange.NizeImportService;
import de.haumacher.phoneblock.ftc.FtcImportService;
import de.haumacher.phoneblock.index.IndexUpdateService;
import de.haumacher.phoneblock.index.google.GoogleUpdateService;
import de.haumacher.phoneblock.index.indexnow.IndexNowUpdateService;
import de.haumacher.phoneblock.jmx.ManagementService;
import de.haumacher.phoneblock.location.LocationService;
import de.haumacher.phoneblock.mail.MailServiceStarter;
import de.haumacher.phoneblock.meta.MetaSearchService;
import de.haumacher.phoneblock.random.SecureRandomService;
import de.haumacher.phoneblock.scheduler.BlocklistVersionService;
import de.haumacher.phoneblock.scheduler.SchedulerService;
import jakarta.servlet.ServletContextEvent;
import jakarta.servlet.ServletContextListener;
import jakarta.servlet.annotation.WebListener;

/**
 * Central controller of services.
 */
@WebListener
public class Application implements ServletContextListener {

	// Lately initialized, since configuration must be applied before.
	private static Logger LOG;

	private ServletContextListener[] _services;

	private static String _contextPath = "/phoneblock";

	public static String getContextPath() {
		return _contextPath;
	}

	@Override
	public void contextInitialized(ServletContextEvent sce) {
		try {
			File configFile;
			try {
				InitialContext initCtx = new InitialContext();
				Context envCtx = (Context) initCtx.lookup("java:comp/env");
				String fileName = (String) envCtx.lookup("log/configfile");

				Properties properties = new Properties();
				configFile = new File(fileName);
				try (FileInputStream in = new FileInputStream(configFile)) {
					properties.load(in);
				}
				Map<String, String> settings = new HashMap<>();
				for (String property : properties.stringPropertyNames()) {
					settings.put(property, properties.getProperty(property));
				}
				Configuration.replace(settings);
			} finally {
				LOG = LoggerFactory.getLogger(Application.class);
			}
			LOG.info("Loaded log configuration from: " + configFile.getAbsolutePath());
		} catch (NamingException ex) {
			LOG.info(ex.getMessage() + ", using default log configuration.");
		} catch (IOException ex) {
			LOG.error("Failed to load log configuration, using default.", ex);
		}

		LOG.info("Starting phoneblock application.");

		_contextPath = sce.getServletContext().getContextPath();
		UIProperties.loadRuntimeSettings();

		IndexUpdateService indexer;
		SchedulerService scheduler;
		DBService db;
		FetchService fetcher;
		MetaSearchService metaSearch;
		MailServiceStarter mail;
		SecureRandomService rnd;
		SipService sip;
		NotificationService notifications;
		_services = new ServletContextListener[] {
			new LocationService(),
			rnd = new SecureRandomService(),
			scheduler = new SchedulerService(),
			indexer = IndexUpdateService.async(scheduler, IndexUpdateService.tee(
				new IndexNowUpdateService(),
				new GoogleUpdateService())),
			mail = new MailServiceStarter(),
			db = new DBService(rnd, indexer, scheduler, mail),
			new DBHealthMonitor(scheduler, db),
			new DnsService(scheduler, db),
			new EMailCheckService(db.getSessionFactory()),
			new DisposableListService(scheduler::scheduler, db.getSessionFactory(), new MailCheckPropertyStore(db.getSessionFactory())),
			new DisposableScraperService(scheduler::scheduler, db.getSessionFactory()),
			fetcher = new FetchService(),
			metaSearch = new MetaSearchService(scheduler, fetcher, indexer),
			new CrawlerService(fetcher, metaSearch),
			sip = new SipService(scheduler, db),
			notifications = new NotificationService(db, mail::getMailService),
			new ManagementService(indexer, db, sip, notifications),
			new AddressBookCache(db),
			new ImapService(scheduler, db, mail),
			new CallRetentionService(scheduler, db),
			new BlocklistVersionService(scheduler, db),
			new FtcImportService(scheduler, db),
			new NizeImportService(scheduler, db, indexer),
			new DiagnosticsService(scheduler, db)
		};

		for (int n = 0, cnt = _services.length; n < cnt; n++) {
			try {
				_services[n].contextInitialized(sce);
			} catch (Exception ex) {
				LOG.error("Failed to initialize service '" + _services[n].getClass().getName() + "'.", ex);
			}
		}
	}

	@Override
	public void contextDestroyed(ServletContextEvent sce) {
		LOG.info("Stopping phoneblock application.");
		for (int n = _services.length - 1; n >= 0; n--) {
			try {
				_services[n].contextDestroyed(sce);
			} catch (Throwable ex) {
				LOG.error("Failed to shut down: " + _services[n], ex);
			}
		}
	}

}
