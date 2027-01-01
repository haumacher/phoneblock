/*
 * Copyright (c) 2022 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.db;

import java.sql.Connection;
import java.sql.SQLException;

import javax.naming.Context;
import javax.naming.InitialContext;
import javax.naming.NamingException;

import org.apache.ibatis.session.Configuration;
import org.apache.ibatis.session.ExecutorType;
import org.apache.ibatis.session.SqlSession;
import org.apache.ibatis.session.SqlSessionFactory;
import org.apache.ibatis.session.TransactionIsolationLevel;
import org.h2.jdbcx.JdbcConnectionPool;
import org.h2.jdbcx.JdbcDataSource;
import org.h2.tools.Server;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

import de.haumacher.phoneblock.db.config.DBConfig;
import de.haumacher.phoneblock.index.IndexUpdateService;
import de.haumacher.phoneblock.mail.MailServiceStarter;
import de.haumacher.phoneblock.random.SecureRandomService;
import de.haumacher.phoneblock.scheduler.SchedulerService;
import jakarta.servlet.ServletContextEvent;
import jakarta.servlet.ServletContextListener;

/**
 * {@link ServletContextListener} starting the database.
 */
public class DBService implements IDBService, ServletContextListener {

	private static final Logger LOG = LoggerFactory.getLogger(DBService.class);

	private static DB INSTANCE;
	
	private Server _server;

	private final IndexUpdateService _indexer;

	private SchedulerService _scheduler;

	private JdbcConnectionPool _pool;

	private MailServiceStarter _mail;

	private SecureRandomService _rnd;
	
	public DBService(SchedulerService scheduler) {
		this(new SecureRandomService(), IndexUpdateService.NONE, scheduler, null);
	}
	
	/** 
	 * Creates a {@link DBService}.
	 */
	public DBService(SecureRandomService rnd, IndexUpdateService indexer, SchedulerService scheduler, MailServiceStarter mail) {
		_rnd = rnd;
		_indexer = indexer;
		_scheduler = scheduler;
		_mail = mail;
	}

	@Override
	public void contextInitialized(ServletContextEvent servletContextEvent) {
		LOG.info("Starting DB service.");
        try {
            org.h2.Driver.load();
			DBConfig config = lookupConfig(servletContextEvent);
			startDB(config);
		} catch (SQLException ex) {
			LOG.error("Failed to start DB.", ex);
		}
	}

	private DBConfig lookupConfig(ServletContextEvent servletContextEvent) {
		DBConfig config = DBConfig.create()
			.setUrl(defaultDbUrl(appName(servletContextEvent)))
			.setUser("phone")
			.setPassword("block")
			.setPort(defaultDbPort());
		
		try {
			InitialContext initCtx = new InitialContext();
			Context envCtx = (Context) initCtx.lookup("java:comp/env");
			
			for (String property : config.properties()) {
				try {
					Object value = envCtx.lookup("db/" + property);
					config.set(property, value);
					LOG.info("Set property '" + property + "': " + config.get(property));
				} catch (NamingException ex) {
					if (!setFromSystemProperty(config, property)) {
						LOG.info(ex.getMessage() + ", using default for property '" + property + "': " + config.get(property));
					}
				}
			}
		} catch (NamingException ex) {
			LOG.info("Not using JNDI configuration: " + ex.getMessage());
		}
		
		return config;
	}

	/**
	 * Sets the given property of the configuration from the system property with the prefix <code>db.</code>.
	 *
	 * <p>
	 * A value that does not fit the type of the property is logged, and the default is kept.
	 * </p>
	 *
	 * @return Whether the system property is set.
	 */
	static boolean setFromSystemProperty(DBConfig config, String property) {
		String name = "db." + property;
		String value = System.getProperty(name);
		if (value == null) {
			return false;
		}

		Object defaultValue = config.get(property);
		try {
			config.set(property, parse(value, defaultValue));
		} catch (IllegalArgumentException ex) {
			LOG.error("Invalid value '{}' of system property '{}', using default: {}", value, name, defaultValue);
		}
		return true;
	}

	/**
	 * Converts the given text to the type of the given default value.
	 */
	private static Object parse(String value, Object defaultValue) {
		if (defaultValue instanceof Integer) {
			return Integer.valueOf(value.trim());
		}
		if (defaultValue instanceof Boolean) {
			String text = value.trim();
			if (text.equalsIgnoreCase("true")) {
				return Boolean.TRUE;
			}
			if (text.equalsIgnoreCase("false")) {
				return Boolean.FALSE;
			}
			throw new IllegalArgumentException("Not a boolean: " + value);
		}
		return value;
	}

	private void startDB(DBConfig config) throws SQLException {
		LOG.info("Opening H2 database: " + config.getUrl() + " for user '" + config.getUser() + "'.");
		JdbcDataSource dataSource = new JdbcDataSource();
		dataSource.setUrl(config.getUrl());
		dataSource.setUser(config.getUser());
		dataSource.setPassword(config.getPassword());

		try {
			if (config.getPort() > 0) {
				LOG.info("Starting DB server: " + config.getUrl() + " at port " + config.getPort());
				_server = Server.createTcpServer("-tcpPort", Integer.toString(config.getPort()), "-tcpAllowOthers");
				_server.start();
			} else {
				LOG.info("No DB server.");
			}
		} catch (Exception ex) {
			LOG.error("Failed to start DB server. ", ex);
		}
		
		_pool = JdbcConnectionPool.create(dataSource);
		INSTANCE = new DB(_rnd.getRnd(), config, _pool, _indexer, _scheduler, _mail == null ? null : _mail.getMailService());

		// Configure blocklist visibility threshold
		int minVisibleVotes = loadMinVisibleVotes();
		INSTANCE.setMinVisibleVotes(minVisibleVotes);
	}

	/**
	 * Loads the minimum visible votes threshold from JNDI or system properties.
	 */
	private int loadMinVisibleVotes() {
		int minVisibleVotes = DB.DEFAULT_MIN_VISIBLE_VOTES;
		try {
			InitialContext initCtx = new InitialContext();
			Context envCtx = (Context) initCtx.lookup("java:comp/env");
			try {
				minVisibleVotes = ((Number) envCtx.lookup("blocklist/minVisibleVotes")).intValue();
			} catch (NamingException ex) {
				String value = System.getProperty("blocklist.minVisibleVotes");
				if (value != null) {
					minVisibleVotes = Integer.parseInt(value);
				}
			}
		} catch (NamingException ex) {
			LOG.info("Not using JNDI configuration for blocklist: {}", ex.getMessage());
		}
		return minVisibleVotes;
	}

	protected int defaultDbPort() {
		return 9095;
	}

	protected String defaultDbUrl(String appName) {
		return "jdbc:h2:/var/lib/tomcat10/work/" + appName + "/h2";
	}
	
	private String appName(ServletContextEvent servletContextEvent) {
		if (servletContextEvent == null) {
			return "phoneblock";
		}
		return appName(servletContextEvent.getServletContext().getContextPath());
	}

	private String appName(String contextPath) {
		return contextPath.replace('/', ' ').trim().replace(' ', '-');
	}

	/**
	 * The {@link DB} singleton.
	 */
	public static DB getInstance() {
		return INSTANCE;
	}

	/**
	 * Access to the database.
	 */
	@Override
	public DB db() {
		return INSTANCE;
	}

	/**
	 * The number of connections currently checked out of the connection pool, or <code>-1</code>
	 * if no pool is active. A steadily climbing value indicates a connection leak.
	 */
	public int getActiveConnections() {
		JdbcConnectionPool pool = _pool;
		return pool == null ? -1 : pool.getActiveConnections();
	}

	/**
	 * A {@link SqlSessionFactory} that lazily delegates to the underlying database.
	 *
	 * <p>
	 * Can be called before this service is initialized. The actual database is
	 * only accessed when a session is opened.
	 * </p>
	 */
	public SqlSessionFactory getSessionFactory() {
		return new SqlSessionFactory() {
			@Override
			public SqlSession openSession() {
				return db().openSession();
			}

			@Override
			public SqlSession openSession(boolean autoCommit) {
				return db().getSessionFactory().openSession(autoCommit);
			}

			@Override
			public SqlSession openSession(Connection connection) {
				return db().getSessionFactory().openSession(connection);
			}

			@Override
			public SqlSession openSession(TransactionIsolationLevel level) {
				return db().getSessionFactory().openSession(level);
			}

			@Override
			public SqlSession openSession(ExecutorType execType) {
				return db().getSessionFactory().openSession(execType);
			}

			@Override
			public SqlSession openSession(ExecutorType execType, boolean autoCommit) {
				return db().getSessionFactory().openSession(execType, autoCommit);
			}

			@Override
			public SqlSession openSession(ExecutorType execType, TransactionIsolationLevel level) {
				return db().getSessionFactory().openSession(execType, level);
			}

			@Override
			public SqlSession openSession(ExecutorType execType, Connection connection) {
				return db().getSessionFactory().openSession(execType, connection);
			}

			@Override
			public Configuration getConfiguration() {
				return db().getSessionFactory().getConfiguration();
			}
		};
	}

    @Override
    public void contextDestroyed(ServletContextEvent servletContextEvent) {
		LOG.info("Stopping DB service.");

        try {
        	try {
        		if (db()  != null) {
        			LOG.info("Stopping database.");
        			db().shutdown();
        			INSTANCE = null;
        		}
        	} finally {
        		if (_server != null) {
        			LOG.info("Stopping database server.");
        			_server.stop();
        			_server = null;
        		}
        	}
		} finally {
			if (_pool != null) {
				try {
					_pool.dispose();
					_pool = null;
				} catch (Exception ex) {
					LOG.error("Connection pool shutdown failed.", ex);
				}
			}
			
			LOG.info("Unloading DB driver.");
			org.h2.Driver.unload();
		}
    }
	
}
